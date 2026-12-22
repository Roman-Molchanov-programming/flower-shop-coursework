#ifndef STOCKEXCEPTION_H
#define STOCKEXCEPTION_H

#include "exceptions/ShopException.h"
#include <string>

class StockException : public ShopException {
public:
    explicit StockException(const std::string& message);
};

#endif
