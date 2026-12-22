#ifndef PRODUCTITEM_H
#define PRODUCTITEM_H

#include "Enums.h"
#include <iosfwd>
#include <string>

class ProductItem {
private:
    std::string title;
    std::string sku;
    double price;
    int stock;
    SupplyCategory category;
    std::string imagePath;

public:
    ProductItem(std::string title,
                std::string sku,
                double price,
                int stock,
                SupplyCategory category,
                std::string imagePath = {});
    virtual ~ProductItem() = default;

    [[nodiscard]] const std::string& getTitle() const;
    [[nodiscard]] const std::string& getSku() const;
    [[nodiscard]] virtual double getPrice() const;
    [[nodiscard]] int getStock() const;
    [[nodiscard]] SupplyCategory getCategory() const;
    [[nodiscard]] const std::string& getImagePath() const;

    void setPrice(double newPrice);
    void setStock(int newStock);
    void updateStock(int delta);
    void setImagePath(std::string newImagePath);

    [[nodiscard]] virtual std::string getSpecification() const = 0;
    [[nodiscard]] virtual std::string getTypeTag() const = 0;

    [[nodiscard]] bool operator==(const ProductItem& other) const noexcept;
    friend std::ostream& operator<<(std::ostream& os, const ProductItem& item);
};

#endif
