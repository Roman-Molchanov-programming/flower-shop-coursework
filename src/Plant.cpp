#include "Plant.h"
#include <sstream>
#include <utility>

Plant::Plant(std::string title,
             std::string sku,
             double price,
             int stock,
             SupplyCategory category,
             PlantType plantType,
             std::string variety,
             std::string originCountry,
             double heightCm,
             std::string careOrFreshnessInfo,
             std::string imagePath)
    : ProductItem(std::move(title), std::move(sku), price, stock, category, std::move(imagePath)),
      plantType(plantType),
      variety(std::move(variety)),
      originCountry(std::move(originCountry)),
      heightCm(heightCm),
      careOrFreshnessInfo(std::move(careOrFreshnessInfo)) {}

PlantType Plant::getPlantType() const {
    return plantType;
}

const std::string& Plant::getVariety() const {
    return variety;
}

const std::string& Plant::getOriginCountry() const {
    return originCountry;
}

double Plant::getHeightCm() const {
    return heightCm;
}

const std::string& Plant::getCareOrFreshnessInfo() const {
    return careOrFreshnessInfo;
}

std::string Plant::getSpecification() const {
    std::ostringstream oss;
    oss << "Сорт: " << variety
        << ", Страна: " << originCountry
        << ", Высота: " << heightCm << " см"
        << ", Уход/свежесть: " << careOrFreshnessInfo;
    return oss.str();
}

std::string Plant::getTypeTag() const {
    return "PLANT";
}
