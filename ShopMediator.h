#pragma once
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <set>
#include <stdexcept>
#include "warehouse/Warehouse.h"
#include "OrderSystem.h"
#include "Logging/ILogger.h"

struct OrderLineInput {
    int productId;
    int quantity;
};

class ShopMediator {
private:
    Warehouse& mainWarehouse_;
    OrderCenter& orderCenter_;
    std::shared_ptr<ILogger> logger_;
    std::unordered_map<std::string, std::shared_ptr<ShippingProxy>> shippingProxies_;
    std::unordered_map<std::string, std::shared_ptr<IPromotion>> promotions_;

    void logEvent(LogLevel level, const std::string& source, const std::string& message) const {
        if (logger_) {
            logger_->log(LogEvent(level, source, message));
        }
    }

public:
    ShopMediator(Warehouse& mainWh, OrderCenter& center, std::shared_ptr<ILogger> logger)
        : mainWarehouse_(mainWh), orderCenter_(center), logger_(std::move(logger)) {
        if (!logger_) {
            throw std::invalid_argument("ShopMediator: logger cannot be null");
        }

        std::set<std::string> standardRegions = { "RU", "Moscow", "SPb", "Kazan" };
        std::set<std::string> pickupRegions = { "RU", "Moscow", "SPb" };

        shippingProxies_["courier"] = std::make_shared<ShippingProxy>(
            std::make_shared<CourierShipping>(), standardRegions, ShippingWeight::fromKg(30.0));
        shippingProxies_["pickup"] = std::make_shared<ShippingProxy>(
            std::make_shared<PickupShipping>(), pickupRegions, ShippingWeight::fromKg(50.0));
        shippingProxies_["post"] = std::make_shared<ShippingProxy>(
            std::make_shared<PostalShipping>(), standardRegions, ShippingWeight::fromKg(20.0));

        promotions_["SALE10"] = std::make_shared<ItemsPercentPromotion>(10);
        promotions_["FREESHIP"] = std::make_shared<FreeShippingPromotion>();
        promotions_["BONUS5"] = std::make_shared<BonusCashbackPromotion>(5);
    }

    void registerGiftPromotion(const std::string& code, const Product& giftProduct) {
        std::shared_ptr<Product> clonedGift(giftProduct.clone());
        promotions_[code] = std::make_shared<GiftItemPromotion>(clonedGift);
    }

    int createOrder(const std::string& customer,
        const std::vector<OrderLineInput>& items,
        const std::string& deliveryType,
        const std::string& region,
        const std::string& promoCode = "none") {
        if (items.empty()) {
            throw std::invalid_argument("Заказ не может быть пустым");
        }

        auto shipIt = shippingProxies_.find(deliveryType);
        if (shipIt == shippingProxies_.end()) {
            logEvent(LogLevel::WARNING, "DELIVERY", "Unknown delivery type requested: " + deliveryType);
            throw std::invalid_argument("Неизвестный способ доставки: " + deliveryType);
        }

        std::shared_ptr<IPromotion> promo = nullptr;
        if (!promoCode.empty() && promoCode != "none") {
            auto promoIt = promotions_.find(promoCode);
            if (promoIt == promotions_.end()) {
                throw std::invalid_argument("Неизвестный промокод: " + promoCode);
            }
            promo = promoIt->second;
        }

        ShippingWeight totalWeight(0);
        for (const auto& line : items) {
            if (line.quantity <= 0) {
                throw std::invalid_argument("Количество товара в заказе должно быть > 0");
            }
            Product* prod = mainWarehouse_.findById(line.productId);
            if (!prod) {
                throw std::invalid_argument("Товар с ID=" + std::to_string(line.productId) + " не найден");
            }
            if (mainWarehouse_.getAvailableQuantity(line.productId) < line.quantity) {
                throw std::runtime_error("Недостаточно доступного товара ID=" + std::to_string(line.productId));
            }
            totalWeight = totalWeight + (ShippingWeight::fromLab1Weight(prod->getWeight()) * line.quantity);
        }

        if (!shipIt->second->isAvailable(totalWeight, region)) {
            logEvent(LogLevel::WARNING, "DELIVERY",
                "Delivery '" + deliveryType + "' unavailable for region '" + region + "' and weight " + totalWeight.format());
            throw std::runtime_error("Доставка '" + deliveryType + "' недоступна для региона '" + region + "' или веса " + totalWeight.format());
        }

        auto order = orderCenter_.createOrder(customer, region);

        for (const auto& line : items) {
            Product* prod = mainWarehouse_.findById(line.productId);
            mainWarehouse_.reserve(line.productId, line.quantity);
            order->addProduct(*prod, line.quantity);
            logEvent(LogLevel::INFO, "WAREHOUSE",
                "Reserved " + std::to_string(line.quantity) + " units of Product #" +
                std::to_string(line.productId) + " (" + prod->getName() + "), available=" +
                std::to_string(mainWarehouse_.getAvailableQuantity(line.productId)));
        }

        order->assignShipping(shipIt->second);
        logEvent(LogLevel::INFO, "DELIVERY",
            "Assigned delivery '" + deliveryType + "' to Order #" + std::to_string(order->id()) +
            " (region: " + region + ", weight: " + totalWeight.format() + ")");

        if (promo) {
            order->applyPromotion(promo);
        }

        logEvent(LogLevel::INFO, "ORDER",
            "Order #" + std::to_string(order->id()) + " created for customer '" + customer +
            "', items: " + std::to_string(items.size()) + ", status: " + statusToString(order->status()));

        return order->id();
    }

    void confirmPayment(int orderId) {
        auto order = orderCenter_.findOrder(orderId);
        if (!order) {
            throw std::invalid_argument("Заказ с ID=" + std::to_string(orderId) + " не найден");
        }
        if (order->status() == OrderStatus::Paid ||
            order->status() == OrderStatus::Shipped ||
            order->status() == OrderStatus::Delivered) {
            throw std::logic_error("Заказ №" + std::to_string(orderId) + " уже оплачен");
        }
        if (order->status() == OrderStatus::Cancelled) {
            throw std::logic_error("Нельзя оплатить отменённый заказ");
        }
        order->changeStatus(OrderStatus::Paid);
        logEvent(LogLevel::INFO, "ORDER",
            "Order #" + std::to_string(orderId) + " status changed to PAID, amount: " + order->totalPayable().format());
    }

    void shipOrder(int orderId) {
        auto order = orderCenter_.findOrder(orderId);
        if (!order) {
            throw std::invalid_argument("Заказ с ID=" + std::to_string(orderId) + " не найден");
        }
        if (order->status() != OrderStatus::Paid) {
            throw std::logic_error("Отправить можно только оплаченный заказ (текущий статус: " + statusToString(order->status()) + ")");
        }
        if (!order->isShippingStillAvailable()) {
            logEvent(LogLevel::WARNING, "DELIVERY",
                "Delivery became unavailable before shipping Order #" + std::to_string(orderId));
            throw std::runtime_error("Доставка для заказа №" + std::to_string(orderId) + " стала недоступна");
        }

        for (const auto& line : order->lines()) {
            if (!line.isGift) {
                mainWarehouse_.commitReserve(line.productId, line.orderedQty.value());
                logEvent(LogLevel::INFO, "WAREHOUSE",
                    "Shipped " + std::to_string(line.orderedQty.value()) + " units of Product #" +
                    std::to_string(line.productId) + " for Order #" + std::to_string(orderId));
            }
        }
        order->changeStatus(OrderStatus::Shipped);
        logEvent(LogLevel::INFO, "ORDER",
            "Order #" + std::to_string(orderId) + " shipped via " + order->region());
    }

    void cancelOrder(int orderId) {
        auto order = orderCenter_.findOrder(orderId);
        if (!order) {
            throw std::invalid_argument("Заказ с ID=" + std::to_string(orderId) + " не найден");
        }
        if (order->status() == OrderStatus::Shipped || order->status() == OrderStatus::Delivered) {
            throw std::logic_error("Нельзя отменить уже отправленный заказ");
        }
        if (order->status() == OrderStatus::Cancelled) {
            throw std::logic_error("Заказ №" + std::to_string(orderId) + " уже отменён");
        }

        for (const auto& line : order->lines()) {
            if (!line.isGift) {
                mainWarehouse_.releaseReserve(line.productId, line.orderedQty.value());
                logEvent(LogLevel::INFO, "WAREHOUSE",
                    "Released reserve of " + std::to_string(line.orderedQty.value()) +
                    " units for Product #" + std::to_string(line.productId));
            }
        }
        order->changeStatus(OrderStatus::Cancelled);
        logEvent(LogLevel::INFO, "ORDER",
            "Order #" + std::to_string(orderId) + " cancelled by user");
    }

    bool hasActiveReservations(int productId) const {
        return mainWarehouse_.getReservedQuantity(productId) > 0;
    }
};
