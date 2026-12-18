#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

#ifdef _WIN32
#include <windows.h>
#endif

#include "CommandsAndHandlers.h"

void runAcceptanceScenarios(ShopFacade& facade) {
    std::cout <<  "  демонстрация приемочных сценариев \n";

    std::vector<std::string> commands = {
        // 1. Справка и наполнение склада
        "help",
        "add product Smartphone \"Учебный телефон\" 1000 1 3",
        "add product Laptop \"Ноутбук Pro\" 5000 2 2",
        "show products",

        // 2. Сценарий А (Основной поток): создание заказа, оплата и отправка
        "create order \"Иван\" 1:2,2:1 courier RU SALE10",
        "show products",
        "confirm payment 1",
        "ship order 1",
        "show orders",
        "show statistics",

        // 3. Сценарий Б (Отмена заказа и возврат резерва ровно один раз)
        "create order \"Анна\" 1:1 pickup Moscow",
        "show products",
        "cancel order 2",
        "cancel order 2", // Повторная отмена -> ошибка, остаток не задвоится
        "show products",

        // 4. Сценарий В (Фиксация цены до оплаты и защита активного заказа)
        "create order \"Пётр\" 1:1 courier SPb",
        "change price 1 1500",    // Меняем цену в каталоге, но в заказе №3 остаётся 1000!
        "remove product 1",       // Ошибка: товар зарезервирован в заказе №3
        "confirm payment 3",
        "confirm payment 3",      // Ошибка: повторная оплата запрещена
        "change price 1 2000",    // Меняем цену в каталоге ПОСЛЕ оплаты заказа №3
        "show orders",
                 


        // 5. Сценарий Г (Атомарность при нехватке 2-й позиции)
        "create order \"Олег\" 2:1,1:10 courier RU", // 2-й позиции не хватает -> 1-я не резервируется!
        "show products",

        // 6. Сценарий Д (Отказ недоступной доставки и ошибочный ввод)
        "create order \"Мария\" 2:1 courier Mars",    // Недоступный регион -> заказ не создаётся
        "unknown command test",                        // Неизвестная команда
        "change price 1 abc"                           // Неверные аргументы известной команды
    };

    for (const auto& cmd : commands) {
        std::cout << "\n> " << cmd << "\n";
        try {
            facade.processInput(cmd);
        }
        catch (const std::exception& ex) {
            std::cout << "[Ошибка] " << ex.what() << "\n";
        }
    }

    std::cout << "\n====================================================================\n"
        << "  ДЕМОНСТРАЦИЯ ЗАВЕРШЕНА. ПЕРЕХОД В ИНТЕРАКТИВНЫЙ РЕЖИМ\n"
        << "====================================================================\n";
}

int main() {
#ifdef _WIN32
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
#endif

    // 1. Инициализируем склады из ЛР №1 (основной и резервный для команды move product)
    std::unordered_map<int, std::unique_ptr<Warehouse>> warehouses;
    warehouses[1] = std::make_unique<Warehouse>(50);
    warehouses[2] = std::make_unique<Warehouse>(50);

    // 2. Инициализируем центр заказов из ЛР №2 (Observer)
    OrderCenter orderCenter;

    // 3. Создаём Посредника и Фасад
    ShopMediator mediator(*warehouses[1], orderCenter);
    ShopFacade facade(*warehouses[1], warehouses, orderCenter, mediator);

    // 4. Собираем Цепочку обязанностей (Product -> Order -> Query)
    auto productHandler = std::make_unique<ProductCommandHandler>();
    auto orderHandler = std::make_unique<OrderCommandHandler>();
    auto queryHandler = std::make_unique<QueryCommandHandler>();

    orderHandler->setNext(std::move(queryHandler));
    productHandler->setNext(std::move(orderHandler));
    facade.setInputHandler(std::move(productHandler));

    // 5. Запускаем демонстрацию всех приёмочных сценариев
    runAcceptanceScenarios(facade);

    // 6. Интерактивный цикл ввода (консоль не закроется, пока не введёте exit)
    std::cout << "Введите команду (или 'help' / 'exit'):\n";
    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) {
            break;
        }
        if (line.empty()) {
            continue;
        }
        if (line == "exit") {
            std::cout << "Завершение работы.\n";
            break;
        }

        try {
            facade.processInput(line);
        }
        catch (const std::exception& ex) {
            std::cout << "[Ошибка] " << ex.what() << "\n";
        }
    }

    return 0;
}
