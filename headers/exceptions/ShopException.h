#ifndef SHOPEXCEPTION_H
#define SHOPEXCEPTION_H

#include <exception>
#include <string>

class ShopException : public std::exception {
private:
    std::string message;

public:
    explicit ShopException(std::string message);

    [[nodiscard]] const char* what() const noexcept override;
    [[nodiscard]] const std::string& getMessage() const noexcept;
};

#endif
