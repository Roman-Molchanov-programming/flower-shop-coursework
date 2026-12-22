#include "Catalog.h"
#include "exceptions/StockException.h"
#include <algorithm>
#include <utility>

void Catalog::addItem(std::unique_ptr<ProductItem> item) {
    if (item == nullptr) {
        return;
    }
    ProductItem* existing = findBySku(item->getSku());
    if (existing != nullptr) {
        existing->updateStock(item->getStock());
        return;
    }
    items.push_back(std::move(item));
}

bool Catalog::removeItemBySku(const std::string& sku) {
    auto it = std::ranges::find_if(items, [&sku](const auto& item) {
        return item->getSku() == sku;
    });
    if (it != items.end()) {
        items.erase(it);
        return true;
    }
    return false;
}

ProductItem* Catalog::findBySku(const std::string& sku) const {
    auto it = std::ranges::find_if(items, [&sku](const auto& item) {
        return item->getSku() == sku;
    });
    return it != items.end() ? it->get() : nullptr;
}

std::vector<ProductItem*> Catalog::findByCategory(SupplyCategory category) const {
    std::vector<ProductItem*> result;
    for (const auto& item : items) {
        if (item->getCategory() == category) {
            result.push_back(item.get());
        }
    }
    return result;
}

std::vector<ProductItem*> Catalog::getAllItems() const {
    std::vector<ProductItem*> result;
    result.reserve(items.size());
    for (const auto& item : items) {
        result.push_back(item.get());
    }
    return result;
}

void Catalog::setItemStock(const std::string& sku, int newStock) {
    ProductItem* item = findBySku(sku);
    if (item == nullptr) {
        throw StockException("Товар с артикулом " + sku + " не найден в каталоге");
    }
    item->setStock(newStock);
}

void Catalog::updateStock(const std::string& sku, int delta) {
    ProductItem* item = findBySku(sku);
    if (item == nullptr) {
        throw StockException("Товар с артикулом " + sku + " не найден в каталоге");
    }
    item->updateStock(delta);
}

void Catalog::clear() {
    items.clear();
}
