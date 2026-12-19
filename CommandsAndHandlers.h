#pragma once
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <stdexcept>
#include "ShopFacade.h"

// (Pattern Command)

class AddProductCommand : public ICommand {
private:
    std::string type_;
    std::string name_;
    int priceRub_;
    double weightKg_;
    int qty_;
public:
    AddProductCommand(std::string type, std::string name, int priceRub, double weightKg, int qty)
        : type_(std::move(type)), name_(std::move(name)),
        priceRub_(priceRub), weightKg_(weightKg), qty_(qty) {
    }

    void execute(ShopFacade& facade) override {
        facade.addProduct(type_, name_, priceRub_, weightKg_, qty_);
    }
};

class ChangePriceCommand : public ICommand {
private:
    int id_;
    int newPriceRub_;
public:
    ChangePriceCommand(int id, int newPriceRub) : id_(id), newPriceRub_(newPriceRub) {}
    void execute(ShopFacade& facade) override {
        facade.changePrice(id_, newPriceRub_);
    }
};

class ChangeQuantityCommand : public ICommand {
private:
    int id_;
    int delta_;
public:
    ChangeQuantityCommand(int id, int delta) : id_(id), delta_(delta) {}
    void execute(ShopFacade& facade) override {
        facade.changeQuantity(id_, delta_);
    }
};

class MoveProductCommand : public ICommand {
private:
    int id_;
    int targetWarehouseId_;
public:
    MoveProductCommand(int id, int targetWh) : id_(id), targetWarehouseId_(targetWh) {}
    void execute(ShopFacade& facade) override {
        facade.moveProduct(id_, targetWarehouseId_);
    }
};

class RemoveProductCommand : public ICommand {
private:
    int id_;
public:
    explicit RemoveProductCommand(int id) : id_(id) {}
    void execute(ShopFacade& facade) override {
        facade.removeProduct(id_);
    }
};

class CreateOrderCommand : public ICommand {
private:
    std::string customer_;
    std::vector<OrderLineInput> items_;
    std::string deliveryType_;
    std::string region_;
    std::string promoCode_;
public:
    CreateOrderCommand(std::string customer, std::vector<OrderLineInput> items,
        std::string deliveryType, std::string region, std::string promoCode)
        : customer_(std::move(customer)), items_(std::move(items)),
        deliveryType_(std::move(deliveryType)), region_(std::move(region)),
        promoCode_(std::move(promoCode)) {
    }

    void execute(ShopFacade& facade) override {
        facade.createOrder(customer_, items_, deliveryType_, region_, promoCode_);
    }
};

class OrderActionCommand : public ICommand {
public:
    enum class Action { ConfirmPayment, Ship, Cancel };
private:
    Action action_;
    int orderId_;
public:
    OrderActionCommand(Action action, int orderId) : action_(action), orderId_(orderId) {}

    void execute(ShopFacade& facade) override {
        switch (action_) {
        case Action::ConfirmPayment: facade.confirmPayment(orderId_); break;
        case Action::Ship:           facade.shipOrder(orderId_); break;
        case Action::Cancel:         facade.cancelOrder(orderId_); break;
        }
    }
};

class QueryCommand : public ICommand {
public:
    enum class Type { ShowProducts, ShowOrders, ShowStatistics, Help };
private:
    Type type_;
public:
    explicit QueryCommand(Type type) : type_(type) {}

    void execute(ShopFacade& facade) override {
        switch (type_) {
        case Type::ShowProducts:   facade.showProducts(); break;
        case Type::ShowOrders:     facade.showOrders(); break;
        case Type::ShowStatistics: facade.showStatistics(); break;
        case Type::Help:           facade.printHelp(); break;
        }
    }
};


inline std::string parseQuotedString(std::istream& iss) {
    iss >> std::ws;
    if (iss.peek() != '"') {
        throw std::invalid_argument("Ожидалась строка в двойных кавычках \"...\"");
    }
    iss.get(); // пропускаем открывающую кавычку
    std::string result;
    if (!std::getline(iss, result, '"')) {
        throw std::invalid_argument("Незакрытая кавычка в аргументе команды");
    }
    return result;
}

inline void ensureNoExtraTokens(std::istream& iss, const std::string& cmdName) {
    std::string extra;
    if (iss >> extra) {
        throw std::invalid_argument("Лишние аргументы для команды '" + cmdName + "': " + extra);
    }
}


// Товарные команды (add/change/move/remove product)
class ProductCommandHandler : public IInputHandler {
public:
    std::unique_ptr<ICommand> handle(const std::string& input) override {
        std::istringstream iss(input);
        std::string w1, w2;
        iss >> w1 >> w2;
        std::string prefix = w1 + " " + w2;

        if (prefix == "add product") {
            std::string type;
            if (!(iss >> type)) {
                throw std::invalid_argument("Формат: add product <Категория> \"<Название>\" <Цена> <Вес> <Кол-во>");
            }
            std::string name = parseQuotedString(iss);
            int price = 0, qty = 0;
            double weight = 0.0;
            if (!(iss >> price >> weight >> qty)) {
                throw std::invalid_argument("Неверные числовые аргументы для add product (ожидаются <Цена> <Вес> <Кол-во>)");
            }
            ensureNoExtraTokens(iss, "add product");
            return std::make_unique<AddProductCommand>(type, name, price, weight, qty);
        }

        if (prefix == "change price") {
            int id = 0, newPrice = 0;
            if (!(iss >> id >> newPrice)) {
                throw std::invalid_argument("Формат: change price <id> <НоваяЦена>");
            }
            ensureNoExtraTokens(iss, "change price");
            return std::make_unique<ChangePriceCommand>(id, newPrice);
        }

        if (prefix == "change quantity") {
            int id = 0, delta = 0;
            if (!(iss >> id >> delta)) {
                throw std::invalid_argument("Формат: change quantity <id> <Дельта>");
            }
            ensureNoExtraTokens(iss, "change quantity");
            return std::make_unique<ChangeQuantityCommand>(id, delta);
        }

        if (prefix == "move product") {
            int id = 0, targetWh = 0;
            std::string toWord;
            if (!(iss >> id >> toWord >> targetWh) || toWord != "to") {
                throw std::invalid_argument("Формат: move product <id> to <warehouseId>");
            }
            ensureNoExtraTokens(iss, "move product");
            return std::make_unique<MoveProductCommand>(id, targetWh);
        }

        if (prefix == "remove product") {
            int id = 0;
            if (!(iss >> id)) {
                throw std::invalid_argument("Формат: remove product <id>");
            }
            ensureNoExtraTokens(iss, "remove product");
            return std::make_unique<RemoveProductCommand>(id);
        }

        // Команда не товарная — передаём следующему звену цепочки
        return IInputHandler::handle(input);
    }
};

// Заказные команды (create order, confirm payment, ship order, cancel order)
class OrderCommandHandler : public IInputHandler {
public:
    std::unique_ptr<ICommand> handle(const std::string& input) override {
        std::istringstream iss(input);
        std::string w1, w2;
        iss >> w1 >> w2;
        std::string prefix = w1 + " " + w2;

        if (prefix == "create order") {
            std::string customer = parseQuotedString(iss);
            std::string itemsToken, delivery, region, promo = "none";
            if (!(iss >> itemsToken >> delivery >> region)) {
                throw std::invalid_argument("Формат: create order \"<Клиент>\" <id1:qty1,id2:qty2> <courier|pickup|post> <Регион> [Промокод]");
            }
            if (iss >> promo) {
                ensureNoExtraTokens(iss, "create order");
            }

            // Разбираем список позиций формата 1:2,3:1
            std::vector<OrderLineInput> items;
            std::stringstream itemsStream(itemsToken);
            std::string pairStr;
            while (std::getline(itemsStream, pairStr, ',')) {
                if (pairStr.empty()) {
                    throw std::invalid_argument("Пустая позиция в списке товаров заказа");
                }
                auto colonPos = pairStr.find(':');
                if (colonPos == std::string::npos || colonPos == 0 || colonPos + 1 >= pairStr.size()) {
                    throw std::invalid_argument("Неверный формат позиции заказа (ожидается id:количество): '" + pairStr + "'");
                }
                int prodId = 0, qty = 0;
                try {
                    size_t idx1 = 0, idx2 = 0;
                    std::string idPart = pairStr.substr(0, colonPos);
                    std::string qtyPart = pairStr.substr(colonPos + 1);
                    prodId = std::stoi(idPart, &idx1);
                    qty = std::stoi(qtyPart, &idx2);
                    if (idx1 != idPart.size() || idx2 != qtyPart.size()) {
                        throw std::invalid_argument("Нечисловое значение");
                    }
                }
                catch (...) {
                    throw std::invalid_argument("ID товара и количество должны быть целыми числами: '" + pairStr + "'");
                }
                items.push_back(OrderLineInput{ prodId, qty });
            }

            return std::make_unique<CreateOrderCommand>(customer, std::move(items), delivery, region, promo);
        }

        if (prefix == "confirm payment") {
            int orderId = 0;
            if (!(iss >> orderId)) {
                throw std::invalid_argument("Формат: confirm payment <orderId>");
            }
            ensureNoExtraTokens(iss, "confirm payment");
            return std::make_unique<OrderActionCommand>(OrderActionCommand::Action::ConfirmPayment, orderId);
        }

        if (prefix == "ship order") {
            int orderId = 0;
            if (!(iss >> orderId)) {
                throw std::invalid_argument("Формат: ship order <orderId>");
            }
            ensureNoExtraTokens(iss, "ship order");
            return std::make_unique<OrderActionCommand>(OrderActionCommand::Action::Ship, orderId);
        }

        if (prefix == "cancel order") {
            int orderId = 0;
            if (!(iss >> orderId)) {
                throw std::invalid_argument("Формат: cancel order <orderId>");
            }
            ensureNoExtraTokens(iss, "cancel order");
            return std::make_unique<OrderActionCommand>(OrderActionCommand::Action::Cancel, orderId);
        }

        return IInputHandler::handle(input);
    }
};

// Информационные запросы и справка (show products/orders/statistics, help)
class QueryCommandHandler : public IInputHandler {
public:
    std::unique_ptr<ICommand> handle(const std::string& input) override {
        std::istringstream iss(input);
        std::string w1, w2;
        iss >> w1;

        if (w1 == "help") {
            ensureNoExtraTokens(iss, "help");
            return std::make_unique<QueryCommand>(QueryCommand::Type::Help);
        }

        if (w1 == "show") {
            iss >> w2;
            if (w2 == "products") {
                ensureNoExtraTokens(iss, "show products");
                return std::make_unique<QueryCommand>(QueryCommand::Type::ShowProducts);
            }
            if (w2 == "orders") {
                ensureNoExtraTokens(iss, "show orders");
                return std::make_unique<QueryCommand>(QueryCommand::Type::ShowOrders);
            }
            if (w2 == "statistics") {
                ensureNoExtraTokens(iss, "show statistics");
                return std::make_unique<QueryCommand>(QueryCommand::Type::ShowStatistics);
            }
            throw std::invalid_argument("Неизвестный параметр для show. Доступно: show products, show orders, show statistics");
        }

        return IInputHandler::handle(input);
    }
};
class SetLoggerCommand : public ICommand {
private:
    std::string type_;
    std::string filename_;
public:
    SetLoggerCommand(std::string type, std::string filename = "")
        : type_(std::move(type)), filename_(std::move(filename)) {
    }

    void execute(ShopFacade& facade) override {
        facade.setLogger(type_, filename_);
    }
};

class SetFormatCommand : public ICommand {
private:
    std::string format_;
public:
    explicit SetFormatCommand(std::string format)
        : format_(std::move(format)) {
    }

    void execute(ShopFacade& facade) override {
        facade.setFormat(format_);
    }
};

// Настройка логирования (set_logger, set_format)
class LoggingCommandHandler : public IInputHandler {
public:
    std::unique_ptr<ICommand> handle(const std::string& input) override {
        std::istringstream iss(input);
        std::string cmd;
        iss >> cmd;

        if (cmd == "set_logger") {
            std::string type;
            if (!(iss >> type)) {
                throw std::invalid_argument("Формат: set_logger <console|file <filename>|null>");
            }
            if (type == "file") {
                std::string filename;
                if (!(iss >> filename)) {
                    throw std::invalid_argument("Формат: set_logger file <filename>");
                }
                ensureNoExtraTokens(iss, "set_logger file");
                return std::make_unique<SetLoggerCommand>(type, filename);
            }
            if (type == "console" || type == "null") {
                ensureNoExtraTokens(iss, "set_logger");
                return std::make_unique<SetLoggerCommand>(type);
            }
            throw std::invalid_argument("Неизвестный тип логгера: " + type + " (доступны: console, file, null)");
        }

        if (cmd == "set_format") {
            std::string format;
            if (!(iss >> format)) {
                throw std::invalid_argument("Формат: set_format <text|json|csv>");
            }
            ensureNoExtraTokens(iss, "set_format");
            return std::make_unique<SetFormatCommand>(format);
        }

        return IInputHandler::handle(input);
    }
};

