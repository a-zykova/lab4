#pragma once
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <set>
#include <stdexcept>
#include "warehouse/Warehouse.h"
#include "OrderSystem.h"

struct OrderLineInput {
    int productId;
    int quantity;
};

class ShopMediator {
private:
    Warehouse& mainWarehouse_;
    OrderCenter& orderCenter_;
    std::unordered_map<std::string, std::shared_ptr<ShippingProxy>> shippingProxies_;
    std::unordered_map<std::string, std::shared_ptr<IPromotion>> promotions_;

public:
    ShopMediator(Warehouse& mainWh, OrderCenter& center)
        : mainWarehouse_(mainWh), orderCenter_(center) {
        // Инициализируем прокси доставки из ЛР №2 с разрешёнными регионами и лимитами веса
        std::set<std::string> standardRegions = { "RU", "Moscow", "SPb", "Kazan" };
        std::set<std::string> pickupRegions = { "RU", "Moscow", "SPb" };

        shippingProxies_["courier"] = std::make_shared<ShippingProxy>(
            std::make_shared<CourierShipping>(), standardRegions, ShippingWeight::fromKg(30.0));
        shippingProxies_["pickup"] = std::make_shared<ShippingProxy>(
            std::make_shared<PickupShipping>(), pickupRegions, ShippingWeight::fromKg(50.0));
        shippingProxies_["post"] = std::make_shared<ShippingProxy>(
            std::make_shared<PostalShipping>(), standardRegions, ShippingWeight::fromKg(20.0));

        // Инициализируем стратегии акций из ЛР №2
        promotions_["SALE10"] = std::make_shared<ItemsPercentPromotion>(10);
        promotions_["FREESHIP"] = std::make_shared<FreeShippingPromotion>();
        promotions_["BONUS5"] = std::make_shared<BonusCashbackPromotion>(5);
    }

    // Позволяет зарегистрировать подарочную акцию на конкретный существующий товар
    void registerGiftPromotion(const std::string& code, const Product& giftProduct) {
        std::shared_ptr<Product> clonedGift(giftProduct.clone());
        promotions_[code] = std::make_shared<GiftItemPromotion>(clonedGift);
    }


    // 1. Атомарное создание заказа 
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

        //  Проверяем наличие ВСЕХ позиций на складе ДО изменения остатков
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

        //  Проверяем доступность доставки через ShippingProxy ДО резервирования товаров
        if (!shipIt->second->isAvailable(totalWeight, region)) {
            throw std::runtime_error("Доставка '" + deliveryType + "' недоступна для региона '" + region + "' или веса " + totalWeight.format());
        }

        //  Создаём заказ в OrderCenter (проверит лимит активных заказов клиента из ЛР №2)
        auto order = orderCenter_.createOrder(customer, region);

        //  Резервируем товары на складе и фиксируем строки заказа (снимок цены)
        for (const auto& line : items) {
            Product* prod = mainWarehouse_.findById(line.productId);
            mainWarehouse_.reserve(line.productId, line.quantity);
            order->addProduct(*prod, line.quantity);
        }

        order->assignShipping(shipIt->second);
        if (promo) {
            order->applyPromotion(promo);
        }

        return order->id();
    }

    // 2. Оплата заказа 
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
        order->changeStatus(OrderStatus::Paid); // Observer обновит статистику оборота ровно один раз
    }

    // 3. Отправка заказа 
    void shipOrder(int orderId) {
        auto order = orderCenter_.findOrder(orderId);
        if (!order) {
            throw std::invalid_argument("Заказ с ID=" + std::to_string(orderId) + " не найден");
        }
        if (order->status() != OrderStatus::Paid) {
            throw std::logic_error("Отправить можно только оплаченный заказ (текущий статус: " + statusToString(order->status()) + ")");
        }
        if (!order->isShippingStillAvailable()) {
            throw std::runtime_error("Доставка для заказа №" + std::to_string(orderId) + " стала недоступна");
        }

        // Списываем физический остаток со склада и снимаем резерв
        for (const auto& line : order->lines()) {
            if (!line.isGift) {
                mainWarehouse_.commitReserve(line.productId, line.orderedQty.value());
            }
        }
        order->changeStatus(OrderStatus::Shipped);
    }

    // 4. Отмена заказа до отправки 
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
            }
        }
        order->changeStatus(OrderStatus::Cancelled);
    }

    bool hasActiveReservations(int productId) const {
        return mainWarehouse_.getReservedQuantity(productId) > 0;
    }
};

