#ifndef EMPLOYEE_H
#define EMPLOYEE_H

#include "Enums.h"
#include "Person.h"
#include <string>

class Employee : public Person {
private:
    std::string position;
    std::string shift;
    EmployeeRole role = EmployeeRole::STAFF;
    std::string login;
    std::string passwordHash;
    std::string passwordSalt;

public:
    Employee(std::string lastName,
             std::string firstName,
             std::string middleName,
             std::string phone,
             std::string position,
             std::string shift = "",
             EmployeeRole role = EmployeeRole::STAFF,
             std::string login = "",
             std::string passwordHash = "",
             std::string passwordSalt = "");

    [[nodiscard]] const std::string& getPosition() const noexcept;
    [[nodiscard]] const std::string& getShift() const noexcept;
    void assignShift(const std::string& newShift);

    [[nodiscard]] EmployeeRole getRole() const noexcept;
    void setRole(EmployeeRole newRole) noexcept;

    [[nodiscard]] const std::string& getLogin() const noexcept;
    void setLogin(const std::string& newLogin);

    [[nodiscard]] const std::string& getPasswordHash() const noexcept;
    [[nodiscard]] const std::string& getPasswordSalt() const noexcept;
    void setPasswordHash(const std::string& hashHex, const std::string& saltHex);
    void setPassword(const std::string& rawPassword);
    [[nodiscard]] bool verifyPassword(const std::string& rawPassword) const;

    [[nodiscard]] static std::string hashWithSalt(const std::string& saltHex, const std::string& rawPassword);
    [[nodiscard]] static std::string generateRandomSalt();

    [[nodiscard]] bool operator==(const Employee& other) const noexcept;
};

#endif
