#include "Accessory.h"
#include <utility>

Accessory::Accessory(std::string title,
                     std::string sku,
                     double price,
                     int stock,
                     SupplyCategory category,
                     AccessoryType accessoryType,
                     std::string materialOrComposition,
                     std::string dimensionsOrVolume,
                     std::string imagePath)
    : ProductItem(std::move(title), std::move(sku), price, stock, category, std::move(imagePath)),
      accessoryType(accessoryType),
      materialOrComposition(std::move(materialOrComposition)),
      dimensionsOrVolume(std::move(dimensionsOrVolume)) {}

AccessoryType Accessory::getAccessoryType() const {
    return accessoryType;
}

const std::string& Accessory::getMaterialOrComposition() const {
    return materialOrComposition;
}

const std::string& Accessory::getDimensionsOrVolume() const {
    return dimensionsOrVolume;
}

std::string Accessory::getSpecification() const {
    return "Материал/состав: " + materialOrComposition + ", Габариты/объем: " + dimensionsOrVolume;
}

std::string Accessory::getTypeTag() const {
    return "ACCESSORY";
}
