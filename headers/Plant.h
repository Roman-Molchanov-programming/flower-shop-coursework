#ifndef PLANT_H
#define PLANT_H

#include "ProductItem.h"
#include <string>

class Plant : public ProductItem {
private:
    PlantType plantType;
    std::string variety;
    std::string originCountry;
    double heightCm;
    std::string careOrFreshnessInfo;

public:
    Plant(std::string title,
          std::string sku,
          double price,
          int stock,
          SupplyCategory category,
          PlantType plantType,
          std::string variety,
          std::string originCountry,
          double heightCm,
          std::string careOrFreshnessInfo,
          std::string imagePath = {});

    [[nodiscard]] PlantType getPlantType() const;
    [[nodiscard]] const std::string& getVariety() const;
    [[nodiscard]] const std::string& getOriginCountry() const;
    [[nodiscard]] double getHeightCm() const;
    [[nodiscard]] const std::string& getCareOrFreshnessInfo() const;

    [[nodiscard]] std::string getSpecification() const override;
    [[nodiscard]] std::string getTypeTag() const override;
};

#endif
