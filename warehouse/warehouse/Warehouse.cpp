#include "Warehouse.h"
#include <algorithm>
#include <stdexcept>


Warehouse::Warehouse(size_t maxSize) : maxSize_(maxSize) {
    if (maxSize == 0) throw std::invalid_argument("Max size must be positive");
}


Warehouse::Warehouse(const Warehouse& other)
    : maxSize_(other.maxSize_), reserved_(other.reserved_) { 
    for (const auto& product : other.products_) {
        products_.push_back(product->clone());
    }
}

Warehouse& Warehouse::operator=(const Warehouse& other) {
    if (this != &other) {
        maxSize_ = other.maxSize_;
        reserved_ = other.reserved_; 
        products_.clear();
        for (const auto& product : other.products_) {
            products_.push_back(product->clone());
        }
    }
    return *this;
}


Warehouse::Warehouse(Warehouse&& other) noexcept
    : products_(std::move(other.products_)),
    maxSize_(other.maxSize_),
    reserved_(std::move(other.reserved_)) {
    other.maxSize_ = 0;
}


Warehouse& Warehouse::operator=(Warehouse&& other) noexcept {
    if (this != &other) {
        products_ = std::move(other.products_);
        maxSize_ = other.maxSize_;
        reserved_ = std::move(other.reserved_); 
        other.maxSize_ = 0;
    }
    return *this;
}


void Warehouse::addProduct(std::unique_ptr<Product> product) {
    if (products_.size() >= maxSize_) {
        throw std::overflow_error("Warehouse is full!");
    }
    products_.push_back(std::move(product));
}

void Warehouse::removeById(int id) {
    if (getReservedQuantity(id) > 0) {
        throw std::logic_error("Ќельз€ удалить товар: он зарезервирован в активных заказах");
    }

    for (auto it = products_.begin(); it != products_.end(); ++it) {
        if ((*it)->getId() == id) {
            reserved_.erase(id);
            products_.erase(it);
            return;
        }
    }
    throw std::invalid_argument("“овар с ID=" + std::to_string(id) + " не найден на складе");
}

void Warehouse::removeByIndex(size_t index) {
    if (index >= products_.size()) {
        throw std::out_of_range("»ндекс товара выходит за пределы склада");
    }

    int id = products_[index]->getId();
    if (getReservedQuantity(id) > 0) {
        throw std::logic_error("Ќельз€ удалить товар: он зарезервирован в активных заказах");
    }

    reserved_.erase(id);
    products_.erase(products_.begin() + index);
}


Product* Warehouse::findById(int id) const {
    for (const auto& p : products_) {
        if (p->getId() == id) return p.get();
    }
    return nullptr;
}

std::vector<Product*> Warehouse::findByCategory(const std::string& category) const {
    std::vector<Product*> result;
    for (const auto& p : products_) {
        if (p->getCategory() == category) result.push_back(p.get());
    }
    return result;
}

std::vector<Product*> Warehouse::findByPrice(const Price& price) const {
    std::vector<Product*> result;
    for (const auto& p : products_) {
        if (p->getPrice().getValue() == price.getValue()) result.push_back(p.get());
    }
    return result;
}


Warehouse::WarehouseIterator Warehouse::begin() {
    return WarehouseIterator(products_.begin(), products_.end());
}
Warehouse::WarehouseIterator Warehouse::end() {
    return WarehouseIterator(products_.end(), products_.end());
}

Warehouse::ConstWarehouseIterator Warehouse::begin() const {
    return ConstWarehouseIterator(products_.cbegin());
}
Warehouse::ConstWarehouseIterator Warehouse::end() const {
    return ConstWarehouseIterator(products_.cend());
}
int Warehouse::getReservedQuantity(int id) const {
    auto it = reserved_.find(id);
    return (it != reserved_.end()) ? it->second : 0;
}

int Warehouse::getAvailableQuantity(int id) const {
    Product* p = findById(id);
    if (!p) {
        throw std::invalid_argument("“овар с ID=" + std::to_string(id) + " не найден на складе");
    }
    return p->getQuantity().getValue() - getReservedQuantity(id);
}

void Warehouse::reserve(int id, int qty) {
    if (qty <= 0) {
        throw std::invalid_argument(" оличество дл€ резервировани€ должно быть больше 0");
    }
    if (getAvailableQuantity(id) < qty) {
        throw std::runtime_error("Ќедостаточно доступного товара на складе дл€ резерва (ID=" + std::to_string(id) + ")");
    }
    reserved_[id] += qty;
}

void Warehouse::releaseReserve(int id, int qty) {
    if (qty <= 0) return;
    auto it = reserved_.find(id);
    if (it == reserved_.end() || it->second < qty) {
        throw std::logic_error("ѕопытка сн€ть резерв больше зарезервированного количества");
    }
    it->second -= qty;
    if (it->second == 0) {
        reserved_.erase(it);
    }
}

void Warehouse::commitReserve(int id, int qty) {
    Product* p = findById(id);
    if (!p) {
        throw std::invalid_argument("“овар не найден при списании резерва");
    }
    releaseReserve(id, qty);
    p->changeQuantity(-qty); // —писываем физический остаток со склада при отправке заказа
}
std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse) {
    if (warehouse.size() == 0) {
        os << "  (склад пуст)";
        return os;
    }
    bool first = true;
    for (const auto* prod : warehouse) {
        if (!first) {
            os << '\n';
        }
        first = false;
        int id = prod->getId();
        os << "  " << *prod
            << " | –езерв: " << warehouse.getReservedQuantity(id)
            << " | ƒоступно: " << warehouse.getAvailableQuantity(id);
    }
    return os;
}

