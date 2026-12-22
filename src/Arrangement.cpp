#include "Arrangement.h"
#include <numeric>
#include <sstream>
#include <utility>

Arrangement::Arrangement(std::string title,
                         std::string sku,
                         int stock,
                         SupplyCategory category,
                         std::vector<FlowerItem> components,
                         double laborCost,
                         std::string style,
                         std::string imagePath)
    : ProductItem(std::move(title), std::move(sku), 0.0, stock, category, std::move(imagePath)),
      components(std::move(components)),
      laborCost(laborCost),
      style(std::move(style)) {
    setPrice(calculateArrangementCost());
}

const std::vector<FlowerItem>& Arrangement::getComponents() const {
    return components;
}

double Arrangement::getLaborCost() const {
    return laborCost;
}

const std::string& Arrangement::getStyle() const {
    return style;
}

void Arrangement::addComponent(const FlowerItem& item) {
    components.push_back(item);
    setPrice(calculateArrangementCost());
}

double Arrangement::calculateArrangementCost() const {
    double itemsTotal = std::accumulate(
        components.begin(),
        components.end(),
        0.0,
        [](double sum, const FlowerItem& item) {
            return sum + (item.purchasePrice * static_cast<double>(item.quantity));
        });
    return itemsTotal + laborCost;
}

double Arrangement::getPrice() const {
    if (components.empty() && ProductItem::getPrice() > 0.0) {
        return ProductItem::getPrice();
    }
    return calculateArrangementCost();
}

std::string Arrangement::getSpecification() const {
    std::ostringstream oss;
    oss << "Стиль: " << style << ", Состав: ";
    for (size_t i = 0; i < components.size(); ++i) {
        oss << components[i].name << " (" << components[i].quantity << " шт.)";
        if (i + 1 < components.size()) {
            oss << ", ";
        }
    }
    return oss.str();
}

std::string Arrangement::getTypeTag() const {
    return "ARRANGEMENT";
}
