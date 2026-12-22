#ifndef ACCESSORY_H
#define ACCESSORY_H

#include "ProductItem.h"
#include <string>

class Accessory : public ProductItem {
private:
    AccessoryType accessoryType;
    std::string materialOrComposition;
    std::string dimensionsOrVolume;

public:
    Accessory(std::string title,
              std::string sku,
              double price,
              int stock,
              SupplyCategory category,
              AccessoryType accessoryType,
              std::string materialOrComposition,
              std::string dimensionsOrVolume,
              std::string imagePath = {});

    [[nodiscard]] AccessoryType getAccessoryType() const;
    [[nodiscard]] const std::string& getMaterialOrComposition() const;
    [[nodiscard]] const std::string& getDimensionsOrVolume() const;

    [[nodiscard]] std::string getSpecification() const override;
    [[nodiscard]] std::string getTypeTag() const override;
};

#endif
