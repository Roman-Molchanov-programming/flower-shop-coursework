#ifndef VALIDATIONEXCEPTION_H
#define VALIDATIONEXCEPTION_H

#include "exceptions/ShopException.h"
#include <string>

class ValidationException : public ShopException {
public:
    explicit ValidationException(const std::string& message);
};

#endif
