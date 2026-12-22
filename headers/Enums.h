#ifndef ENUMS_H
#define ENUMS_H

#include <string>

enum class SupplyCategory {
    CUT_FLOWERS,
    POTTED_AND_EXOTIC_PLANTS,
    DRIED_FLOWERS,
    POTS_AND_VASES,
    CARE_AND_SOIL,
    PACKAGING_AND_RIBBONS
};

enum class PlantType {
    CUT_FLOWER,
    POTTED_PLANT,
    SUCCULENT,
    BONSAI,
    DRIED_STABILIZED
};

enum class AccessoryType {
    VASE,
    POT_CACHEPOT,
    SOIL_DRAINAGE,
    FERTILIZER_PRESERVATIVE,
    WATERING_TOOLS,
    RIBBON_PACKAGING
};

enum class OrderStatus {
    NEW,
    ASSEMBLING,
    DELIVERY,
    COMPLETED,
    CANCELLED
};

enum class DeliveryMethod {
    PICKUP,
    DELIVERY
};

enum class EmployeeRole {
    STAFF,
    ADMIN
};

[[nodiscard]] inline bool isPlantSupplyCategory(SupplyCategory category) noexcept {
    return category == SupplyCategory::CUT_FLOWERS ||
           category == SupplyCategory::POTTED_AND_EXOTIC_PLANTS ||
           category == SupplyCategory::DRIED_FLOWERS;
}

[[nodiscard]] inline std::string categoryNameRu(SupplyCategory category) {
    switch (category) {
        case SupplyCategory::CUT_FLOWERS: return "Срезанные цветы";
        case SupplyCategory::POTTED_AND_EXOTIC_PLANTS: return "Горшечные и экзотика";
        case SupplyCategory::DRIED_FLOWERS: return "Сухоцветы";
        case SupplyCategory::POTS_AND_VASES: return "Горшки и вазы";
        case SupplyCategory::CARE_AND_SOIL: return "Уход и грунт";
        case SupplyCategory::PACKAGING_AND_RIBBONS: return "Упаковка и ленты";
    }
    return "Прочее";
}

#endif
