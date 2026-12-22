#ifndef CATALOG_H
#define CATALOG_H

#include "ProductItem.h"
#include <memory>
#include <string>
#include <vector>

class Catalog {
private:
    std::vector<std::unique_ptr<ProductItem>> items;

public:
    Catalog() = default;

    void addItem(std::unique_ptr<ProductItem> item);
    bool removeItemBySku(const std::string& sku);
    [[nodiscard]] ProductItem* findBySku(const std::string& sku) const;
    [[nodiscard]] std::vector<ProductItem*> findByCategory(SupplyCategory category) const;
    [[nodiscard]] std::vector<ProductItem*> getAllItems() const;
    void setItemStock(const std::string& sku, int newStock);
    void updateStock(const std::string& sku, int delta);
    void clear();
};

#endif
