#ifndef FLOWERITEM_H
#define FLOWERITEM_H

#include <string>

struct FlowerItem {
    std::string sku;
    std::string name;
    std::string variety;
    double stemLengthCm = 0.0;
    int quantity = 0;
    double purchasePrice = 0.0;
};

#endif
