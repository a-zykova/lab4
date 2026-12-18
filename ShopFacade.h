#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <stdexcept>
#include "ShopMediator.h"
#include "warehouse/warehouse/Factories.h"

class ShopFacade;

class ICommand {
public:
    virtual ~ICommand() = default;
    virtual void execute(ShopFacade& facade) = 0;
};

class IInputHandler {
protected:
    std::unique_ptr<IInputHandler> next_;
public:
    virtual ~IInputHandler() = default;

    IInputHandler* setNext(std::unique_ptr<IInputHandler> next) {
        next_ = std::move(next);
        return next_.get();
    }

    virtual std::unique_ptr<ICommand> handle(const std::string& input) {
        if (next_) {
            return next_->handle(input);
        }
        throw std::invalid_argument("Неизвестная команда. Введите 'help' для просмотра списка команд.");
    }
};

class ShopFacade {
private:
    Warehouse& mainWarehouse_;
    std::unordered_map<int, std::unique_ptr<Warehouse>>& warehouses_;
    OrderCenter& orderCenter_;
    ShopMediator& mediator_;
    std::unique_ptr<IInputHandler> inputChain_;

public:
    ShopFacade(Warehouse& mainWh,
        std::unordered_map<int, std::unique_ptr<Warehouse>>& warehouses,
        OrderCenter& center,
        ShopMediator& mediator)
        : mainWarehouse_(mainWh), warehouses_(warehouses),
        orderCenter_(center), mediator_(mediator) {
    }

    void setInputHandler(std::unique_ptr<IInputHandler> chain) {
        inputChain_ = std::move(chain);
    }

    // Единый вход для обработки текстовых команд пользователя
    void processInput(const std::string& rawInput) {
        if (!inputChain_) {
            throw std::runtime_error("Цепочка обработчиков ввода не настроена");
        }
        auto command = inputChain_->handle(rawInput);
        if (command) {
            command->execute(*this);
        }
    }

    // --- 1. Операции с товарами (делегируют в Warehouse и фабрики ЛР №1) ---
    void addProduct(const std::string& type, const std::string& name,
        int priceRub, double weightKg, int qty) {
        if (priceRub < 0) throw std::invalid_argument("Цена не может быть отрицательной");
        if (weightKg <= 0) throw std::invalid_argument("Вес должен быть больше 0");
        if (qty < 0) throw std::invalid_argument("Количество не может быть отрицательным");

        std::unique_ptr<ProductFactory> factory;
        if (type == "Smartphone")      factory = std::make_unique<SmartphoneFactory>();
        else if (type == "Laptop")     factory = std::make_unique<LaptopFactory>();
        else if (type == "TShirt")     factory = std::make_unique<TShirtFactory>();
        else if (type == "Jacket")     factory = std::make_unique<JacketFactory>();
        else if (type == "Milk")       factory = std::make_unique<MilkFactory>();
        else if (type == "Bread")      factory = std::make_unique<BreadFactory>();
        else {
            throw std::invalid_argument("Неизвестная категория товара: '" + type +
                "'. Доступны: Smartphone, Laptop, TShirt, Jacket, Milk, Bread");
        }

        auto product = factory->createProduct(
            Product::nextId_,
            name,
            priceRub,
            qty,
            weightKg
        );
        int id = product->getId();
        mainWarehouse_.addProduct(std::move(product));
        std::cout << "[OK] Товар добавлен: ID=" << id << " (" << name << ", " << priceRub << " руб., " << qty << " шт.)\n";
    }

    void changePrice(int id, int newPriceRub) {
        if (newPriceRub < 0) throw std::invalid_argument("Цена не может быть отрицательной");
        Product* p = mainWarehouse_.findById(id);
        if (!p) throw std::invalid_argument("Товар с ID=" + std::to_string(id) + " не найден");

        p->setPrice(Price(newPriceRub));
        std::cout << "[OK] Цена товара ID=" << id << " изменена на " << newPriceRub << " руб.\n";
    }

    void changeQuantity(int id, int delta) {
        Product* p = mainWarehouse_.findById(id);
        if (!p) throw std::invalid_argument("Товар с ID=" + std::to_string(id) + " не найден");

        int newPhysical = p->getQuantity().getValue() + delta;
        if (newPhysical < mainWarehouse_.getReservedQuantity(id)) {
            throw std::logic_error("Нельзя уменьшить остаток ниже зарезервированного количества (" +
                std::to_string(mainWarehouse_.getReservedQuantity(id)) + " шт.)");
        }
        p->changeQuantity(delta);
        std::cout << "[OK] Остаток товара ID=" << id << " изменён на " << delta
            << " (текущий физический остаток: " << p->getQuantity().getValue() << " шт.)\n";
    }

    void moveProduct(int id, int targetWarehouseId) {
        if (mediator_.hasActiveReservations(id)) {
            throw std::logic_error("Нельзя переместить товар ID=" + std::to_string(id) + ": есть активные резервы в заказах");
        }
        Product* p = mainWarehouse_.findById(id);
        if (!p) throw std::invalid_argument("Товар с ID=" + std::to_string(id) + " не найден на основном складе");

        auto whIt = warehouses_.find(targetWarehouseId);
        if (whIt == warehouses_.end()) {
            throw std::invalid_argument("Склад назначения №" + std::to_string(targetWarehouseId) + " не найден");
        }

        p->transferTo(*whIt->second);
        mainWarehouse_.removeById(id);
        std::cout << "[OK] Товар ID=" << id << " перемещён на склад №" << targetWarehouseId << "\n";
    }

    void removeProduct(int id) {
        if (!mainWarehouse_.findById(id)) {
            throw std::invalid_argument("Товар с ID=" + std::to_string(id) + " не найден на складе");
        }
        if (mediator_.hasActiveReservations(id)) {
            throw std::logic_error("Нельзя удалить товар ID=" + std::to_string(id) + ": есть активные резервы в заказах");
        }
        mainWarehouse_.removeById(id);
        std::cout << "[OK] Товар ID=" << id << " удалён со склада\n";
    }


    void showProducts() const {
        std::cout << "\n--- КАТАЛОГ ОСНОВНОГО СКЛАДА (через WarehouseIterator ЛР №1) ---\n";
        if (mainWarehouse_.size() == 0) {
            std::cout << "  (склад пуст)\n";
            return;
        }
        for (const auto* prod : mainWarehouse_) {
            int id = prod->getId();
            std::cout << "  ID: " << id
                << " | [" << prod->getCategory() << "] " << prod->getName()
                << " | Цена: " << prod->getPrice().getValue() << " руб."
                << " | Вес: " << prod->getWeight().getValue()
                << " | Физич.: " << prod->getQuantity().getValue()
                << " | Резерв: " << mainWarehouse_.getReservedQuantity(id)
                << " | Доступно: " << mainWarehouse_.getAvailableQuantity(id) << "\n";
        }
    }

    // --- 2. Операции с заказами (делегируют в ShopMediator и OrderCenter ЛР №2) ---
    void createOrder(const std::string& customer,
        const std::vector<OrderLineInput>& items,
        const std::string& deliveryType,
        const std::string& region,
        const std::string& promoCode) {
        int orderId = mediator_.createOrder(customer, items, deliveryType, region, promoCode);
        std::cout << "[OK] Создан заказ №" << orderId << " для клиента '" << customer << "'\n";
    }

    void confirmPayment(int orderId) {
        mediator_.confirmPayment(orderId);
        std::cout << "[OK] Оплата заказа №" << orderId << " подтверждена (Paid)\n";
    }

    void shipOrder(int orderId) {
        mediator_.shipOrder(orderId);
        std::cout << "[OK] Заказ №" << orderId << " отправлен (Shipped), резерв списан со склада\n";
    }

    void cancelOrder(int orderId) {
        mediator_.cancelOrder(orderId);
        std::cout << "[OK] Заказ №" << orderId << " отменён (Cancelled), резерв возвращён на склад\n";
    }

    void showOrders() const {
        std::cout << "\n--- СПИСОК ЗАКАЗОВ (OrderCenter ЛР №2) ---\n";
        const auto& all = orderCenter_.allOrders();
        if (all.empty()) {
            std::cout << "  (заказов нет)\n";
            return;
        }
        for (const auto& ord : all) {
            std::cout << ord->summary() << "\n";
        }
    }

    void showStatistics() const {
        std::cout << "\n--- СТАТИСТИКА МАГАЗИНА (Observer ЛР №2) ---\n"
            << "  Всего заказов:    " << orderCenter_.allOrders().size() << "\n"
            << "  Валовый оборот:   " << orderCenter_.grossTurnover().format() << "\n"
            << "  Возвраты:         " << orderCenter_.totalRefunds().format() << "\n"
            << "  Чистая выручка:   " << orderCenter_.netTurnover().format() << "\n";
    }

    void printHelp() const {
        std::cout << "\n=== СПРАВКА ПО КОМАНДАМ (Единицы: цена в рублях, вес в ед. склада) ===\n"
            << "  add product <Smartphone|Laptop|TShirt|Jacket|Milk|Bread> \"<Название>\" <Цена> <Вес> <Кол-во>\n"
            << "  change price <id> <НоваяЦена>\n"
            << "  change quantity <id> <Дельта (+/- целое)>\n"
            << "  move product <id> to <warehouseId>\n"
            << "  remove product <id>\n"
            << "  show products\n"
            << "  create order \"<Клиент>\" <id1:qty1,id2:qty2> <courier|pickup|post> <Регион> [SALE10|FREESHIP|BONUS5]\n"
            << "  confirm payment <orderId>\n"
            << "  ship order <orderId>\n"
            << "  cancel order <orderId>\n"
            << "  show orders\n"
            << "  show statistics\n"
            << "  help\n"
            << "  exit\n\n";
    }
};
