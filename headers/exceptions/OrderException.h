#ifndef ORDEREXCEPTION_H
#define ORDEREXCEPTION_H

#include "exceptions/ShopException.h"
#include <string>

class OrderException : public ShopException {
public:
    explicit OrderException(const std::string& message);
};

#endif
