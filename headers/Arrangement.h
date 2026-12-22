#ifndef ARRANGEMENT_H
#define ARRANGEMENT_H

#include "FlowerItem.h"
#include "ProductItem.h"
#include <string>
#include <vector>

class Arrangement : public ProductItem {
private:
    std::vector<FlowerItem> components;
    double laborCost;
    std::string style;

public:
    Arrangement(std::string title,
                std::string sku,
                int stock,
                SupplyCategory category,
                std::vector<FlowerItem> components,
                double laborCost,
                std::string style,
                std::string imagePath = {});

    [[nodiscard]] const std::vector<FlowerItem>& getComponents() const;
    [[nodiscard]] double getLaborCost() const;
    [[nodiscard]] const std::string& getStyle() const;

    void addComponent(const FlowerItem& item);
    [[nodiscard]] double calculateArrangementCost() const;
    [[nodiscard]] double getPrice() const override;

    [[nodiscard]] std::string getSpecification() const override;
    [[nodiscard]] std::string getTypeTag() const override;
};

#endif
