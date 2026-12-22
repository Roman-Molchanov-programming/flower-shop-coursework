#include "ProductItem.h"
#include "exceptions/StockException.h"
#include "exceptions/ValidationException.h"
#include <ostream>
#include <utility>

ProductItem::ProductItem(std::string title,
                         std::string sku,
                         double price,
                         int stock,
                         SupplyCategory category,
                         std::string imagePath)
    : title(std::move(title)),
      sku(std::move(sku)),
      price(price),
      stock(stock),
      category(category),
      imagePath(std::move(imagePath)) {
    if (this->price < 0.0) {
        throw ValidationException("Цена товара не может быть отрицательной");
    }
    if (this->stock < 0) {
        throw StockException("Остаток товара не может быть отрицательным");
    }
}

const std::string& ProductItem::getTitle() const {
    return title;
}

const std::string& ProductItem::getSku() const {
    return sku;
}

double ProductItem::getPrice() const {
    return price;
}

int ProductItem::getStock() const {
    return stock;
}

SupplyCategory ProductItem::getCategory() const {
    return category;
}

const std::string& ProductItem::getImagePath() const {
    return imagePath;
}

void ProductItem::setPrice(double newPrice) {
    if (newPrice < 0.0) {
        throw ValidationException("Цена товара не может быть отрицательной");
    }
    price = newPrice;
}

void ProductItem::setStock(int newStock) {
    if (newStock < 0) {
        throw StockException("Остаток товара не может быть меньше нуля");
    }
    stock = newStock;
}

void ProductItem::updateStock(int delta) {
    if (stock + delta < 0) {
        throw StockException("Недостаточно товара на складе для списания");
    }
    stock += delta;
}

void ProductItem::setImagePath(std::string newImagePath) {
    imagePath = std::move(newImagePath);
}

bool ProductItem::operator==(const ProductItem& other) const noexcept {
    return sku == other.sku;
}

std::ostream& operator<<(std::ostream& os, const ProductItem& item) {
    os << "[" << item.getSku() << "] " << item.getTitle()
       << " (" << item.getTypeTag() << ") — "
       << item.getPrice() << " BYN, остаток: " << item.getStock() << " шт.";
    return os;
}
