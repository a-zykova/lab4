#pragma once
#include "StoreDomain.h"
#include <map>
#include <unordered_map>
#include <set>
#include "Logging/ILogger.h"



class IShippingStrategy {
public:
    virtual ~IShippingStrategy() = default;
    virtual std::string name() const = 0;
    virtual int tariffVersion() const noexcept = 0;
    virtual bool supportsWeight(ShippingWeight totalWeight) const = 0;
    virtual Money computeCost(ShippingWeight totalWeight, const std::string& region) const = 0;
};

class CourierShipping : public IShippingStrategy {
public:
    std::string name() const override { return "Курьерская доставка"; }
    int tariffVersion() const noexcept override { return 1; }
    bool supportsWeight(ShippingWeight w) const override { return w <= ShippingWeight::fromKg(20.0); }
    Money computeCost(ShippingWeight w, const std::string& region) const override;
};

class PickupShipping : public IShippingStrategy {
public:
    std::string name() const override { return "Самовывоз из ПВЗ"; }
    int tariffVersion() const noexcept override { return 1; }
    bool supportsWeight(ShippingWeight w) const override { return w <= ShippingWeight::fromKg(50.0); }
    Money computeCost(ShippingWeight w, const std::string& region) const override;
};

class PostalShipping : public IShippingStrategy {
public:
    std::string name() const override { return "Почтовая пересылка"; }
    int tariffVersion() const noexcept override { return 1; }
    bool supportsWeight(ShippingWeight w) const override { return w <= ShippingWeight::fromKg(10.0); }
    Money computeCost(ShippingWeight w, const std::string& region) const override;
};

class ShippingProxy : public IShippingStrategy {
private:
    std::shared_ptr<IShippingStrategy> target_;
    std::set<std::string> supportedRegions_;
    ShippingWeight maxAllowedWeight_;
    mutable std::unordered_map<std::string, Money> quoteCache_;
    mutable std::vector<std::string> auditLog_;

    std::string makeCacheKey(ShippingWeight w, const std::string& region) const;
    void recordLog(const std::string& entry) const;

public:
    explicit ShippingProxy(std::shared_ptr<IShippingStrategy> target,
        std::set<std::string> regions = { "Москва", "Санкт-Петербург", "Киров", "Новосибирск" },
        ShippingWeight maxWeight = ShippingWeight::fromKg(1500.0));

    std::string name() const override { return target_->name() + " (Proxy)"; }
    int tariffVersion() const noexcept override { return target_->tariffVersion(); }
    bool isAvailable(ShippingWeight totalWeight, const std::string& region) const;
    bool supportsWeight(ShippingWeight totalWeight) const override;
    Money computeCost(ShippingWeight totalWeight, const std::string& region) const override;

    const std::vector<std::string>& logs() const noexcept { return auditLog_; }
    void clearCache() { quoteCache_.clear(); }
};

// промоакции и бонусы

class Order; // предварительное объявление


class IPromotion {
public:
    virtual ~IPromotion() = default;
    virtual std::string code() const = 0;
    virtual void applyTo(Order& order) const = 0;
};

class ItemsPercentPromotion : public IPromotion {
private:
    int percent_;
public:
    explicit ItemsPercentPromotion(int percent);
    std::string code() const override { return "Скидка " + std::to_string(percent_) + "% на товары"; }
    void applyTo(Order& order) const override;
};

class BonusCashbackPromotion : public IPromotion {
private:
    int percent_;
public:
    explicit BonusCashbackPromotion(int percent);
    std::string code() const override { return "Кэшбэк " + std::to_string(percent_) + "% бонусами"; }
    void applyTo(Order& order) const override;
};

class FreeShippingPromotion : public IPromotion {
public:
    std::string code() const override { return "Бесплатная доставка"; }
    void applyTo(Order& order) const override;
};

class GiftItemPromotion : public IPromotion {
private:
    std::shared_ptr<Product> giftProduct_;
public:
    explicit GiftItemPromotion(std::shared_ptr<Product> gift);
    std::string code() const override { return "Подарок: " + giftProduct_->getName(); }
    void applyTo(Order& order) const override;
};

// СТРОКА ЗАКАЗА И ЗАКАЗ

struct OrderLine {
    int productId;
    std::string title;
    Money unitPriceSnapshot;
    ShippingWeight unitWeight;
    OrderQuantity orderedQty;
    bool isGift = false;

    Money lineTotal() const { return isGift ? Money(0) : unitPriceSnapshot * orderedQty.value(); }
    ShippingWeight lineWeight() const { return unitWeight * orderedQty.value(); }
};

class Order : public OrderPublisher {
private:
    inline static int nextOrderId_ = 1001;
    int id_;
    std::string customer_;
    std::string region_;
    OrderStatus status_ = OrderStatus::Created;

    std::vector<OrderLine> lines_;
    std::shared_ptr<ShippingProxy> shipping_;
    std::vector<std::shared_ptr<IPromotion>> promotions_;

    // Состояние расчётов и защита от повторного начисления
    int itemsDiscountPercent_ = 0;
    bool freeShipping_ = false;
    Money pendingCashback_{ 0 };
    Money creditedBonus_{ 0 };
    bool giftGranted_ = false;

    // Зафиксированные значения после оплаты 
    bool isLocked_ = false;
    Money lockedTotal_{ 0 };
    Money lockedShipping_{ 0 };

    void ensureEditable() const;
    bool isValidTransition(OrderStatus next) const;

public:
    Order(std::string customer, std::string region);

    int id() const noexcept { return id_; }
    const std::string& customer() const noexcept { return customer_; }
    const std::string& region() const noexcept { return region_; }
    OrderStatus status() const noexcept { return status_; }
    const std::vector<OrderLine>& lines() const noexcept { return lines_; }
    Money creditedBonus() const noexcept { return creditedBonus_; }

    Order& addProduct(Product& product, int qty);
    Order& addGiftLine(const Product& giftProduct);
    Order& assignShipping(std::shared_ptr<ShippingProxy> shipping);
    Order& applyPromotion(std::shared_ptr<IPromotion> promo);

    // Модификаторы для стратегий промоакций
    void setItemsDiscountPercent(int pct);
    void enableFreeShipping() { ensureEditable(); freeShipping_ = true; }
    void setPendingCashbackPercent(int pct);
    bool hasGift() const noexcept { return giftGranted_; }
    void markGiftGranted() { giftGranted_ = true; }

    // Расчётные методы
    ShippingWeight totalWeight() const;
    Money rawItemsSubtotal() const;
    Money discountedItemsSubtotal() const;
    Money shippingCost() const;
    Money totalPayable() const;

    // Управление жизненным циклом статусов
    void changeStatus(OrderStatus nextStatus);
    std::string summary() const;
    bool isShippingStillAvailable() const {
        return shipping_ && shipping_->isAvailable(totalWeight(), region_);
    }

};
std::ostream& operator<<(std::ostream& os, const Order& order);


// ЦЕНТР УПРАВЛЕНИЯ ЗАКАЗАМИ 

class OrderCenter : public IOrderListener {
private:
    static constexpr int kMaxActiveOrdersPerCustomer = 5;
    std::vector<std::shared_ptr<Order>> orders_;
    Money grossTurnover_{ 0 };   // Валовый оборот (все оплаты)
    Money totalRefunds_{ 0 };    // Возвраты (отмены после оплаты)
    std::map<std::string, Money> customerBonusWallet_;
    std::shared_ptr<ILogger> logger_;


public:
    explicit OrderCenter(std::shared_ptr<ILogger> logger = nullptr)
        : logger_(std::move(logger)) {
    }
    std::shared_ptr<Order> createOrder(const std::string& customer, const std::string& region);
    int activeOrdersCount(const std::string& customer) const;
    Money grossTurnover() const noexcept { return grossTurnover_; }
    Money totalRefunds() const noexcept { return totalRefunds_; }
    Money netTurnover() const noexcept { return grossTurnover_ - totalRefunds_; }
    Money customerBonuses(const std::string& customer) const;
    const std::vector<std::shared_ptr<Order>>& allOrders() const noexcept { return orders_; }

    std::shared_ptr<Order> findOrder(int orderId) const {
        for (const auto& o : orders_) {
            if (o->id() == orderId) return o;
        }
        return nullptr;
       

    }

    void onOrderStatusChanged(const OrderStatusEvent& event) override;

};
