#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

#ifdef _WIN32
#include <windows.h>
#endif

#include "CommandsAndHandlers.h"

void executeBatch(ShopFacade& facade, const std::vector<std::string>& commands) {
    for (const auto& cmd : commands) {
        std::cout << "\n> " << cmd << "\n";
        try {
            facade.processInput(cmd);
        }
        catch (const std::exception& ex) {
            std::cout << "[Ошибка] " << ex.what() << "\n";
        }
    }
}

void printFileTail(const std::string& filename) {
    std::ifstream in(filename);
    if (!in.is_open()) {
        std::cout << "[Файл '" << filename << "' не найден]\n";
        return;
    }
    std::cout << "\n--- СОДЕРЖИМОЕ ФАЙЛА '" << filename << "' ---\n";
    std::string line;
    while (std::getline(in, line)) {
        std::cout << line << "\n";
    }
    std::cout << "------------------------------------------\n";
}

void runLab4DemoScenarios(ShopFacade& facade) {
    std::cout << "====================================================================\n"
        << "  ДЕМОНСТРАЦИОННЫЕ СЦЕНАРИИ ЛР №4 (СИСТЕМА ЛОГИРОВАНИЯ)\n"
        << "====================================================================\n";

    // Сценарий 1: Логирование в консоль в текстовом формате
    std::cout << "\n>>> СЦЕНАРИЙ 1: Консольный логгер + текстовый формат (text) <<<\n";
    executeBatch(facade, {
        "set_logger console",
        "set_format text",
        "add product Smartphone \"Galaxy S25\" 50000 0.2 5",
        "add product Laptop \"ThinkPad X1\" 120000 1.4 3",
        "change price 1 48000",
        "create order \"Иван\" 1:2,2:1 courier Moscow SALE10",
        "confirm payment 1001",
        "ship order 1001"
        });

    // Сценарий 2: Логирование в файл в формате JSON
    std::cout << "\n>>> СЦЕНАРИЙ 2: Файловый логгер (RAII) + формат JSON (json) <<<\n";
    executeBatch(facade, {
        "set_logger file session_logs.json",
        "set_format json",
        "add product Milk \"Молоко фермерское\" 120 1.0 10",
        "create order \"Анна\" 3:2 pickup SPb FREESHIP",
        "confirm payment 1002",
        "cancel order 1002"
        });
    printFileTail("session_logs.json");

    // Сценарий 3: Логирование ошибки (ERROR / WARNING) и переключение на NullLogger
    std::cout << "\n>>> СЦЕНАРИЙ 3: Фиксация ошибок и отключение логов (NullLogger) <<<\n";
    executeBatch(facade, {
        "set_logger console",
        "set_format text",
        "create order \"Олег\" 1:99 courier Moscow", 
        "create order \"Мария\" 2:1 courier Mars",   
        "set_logger null",                           
        "add product Bread \"Батон нарезной\" 60 0.4 20",
        "change price 4 65"
        });

    // Сценарий 4: Динамическая смена формата (CSV -> text) без потери данных
    std::cout << "\n>>> СЦЕНАРИЙ 4: Динамическая смена формата на лету (CSV -> text) <<<\n";
    executeBatch(facade, {
        "set_logger console",
        "set_format csv",
        "create order \"Пётр\" 4:3 post Kazan BONUS5",
        "confirm payment 1003",
        "set_format text",
        "ship order 1003",
        "show products",
        "show orders",
        "show statistics"
        });

    std::cout << "\n====================================================================\n"
        << "  ДЕМОНСТРАЦИЯ ЗАВЕРШЕНА. ПЕРЕХОД В ИНТЕРАКТИВНЫЙ РЕЖИМ\n"
        << "====================================================================\n";
}

int main() {
#ifdef _WIN32
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
#endif

    // 1. Создаём прокси логирования (по умолчанию: ConsoleLogger + TextFormatter)
    auto loggingProxy = std::make_shared<LoggingProxy>();

    // 2. Инициализируем склады из ЛР №1
    std::unordered_map<int, std::unique_ptr<Warehouse>> warehouses;
    warehouses[1] = std::make_unique<Warehouse>(50);
    warehouses[2] = std::make_unique<Warehouse>(50);

    // 3. Инициализируем центр заказов (ЛР №2) с передачей логгера
    OrderCenter orderCenter(loggingProxy);

    // 4. Создаём Посредника и Фасад с единым LoggingProxy
    ShopMediator mediator(*warehouses[1], orderCenter, loggingProxy);
    ShopFacade facade(*warehouses[1], warehouses, orderCenter, mediator, loggingProxy);

    // 5. Собираем Цепочку обязанностей (Product -> Order -> Query -> Logging)
    auto productHandler = std::make_unique<ProductCommandHandler>();
    auto orderHandler = std::make_unique<OrderCommandHandler>();
    auto queryHandler = std::make_unique<QueryCommandHandler>();
    auto loggingHandler = std::make_unique<LoggingCommandHandler>();

    queryHandler->setNext(std::move(loggingHandler));
    orderHandler->setNext(std::move(queryHandler));
    productHandler->setNext(std::move(orderHandler));
    facade.setInputHandler(std::move(productHandler));

    // 6. Запускаем 4 демонстрационных сценария ЛР №4
    runLab4DemoScenarios(facade);

    // 7. Интерактивный цикл ввода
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
