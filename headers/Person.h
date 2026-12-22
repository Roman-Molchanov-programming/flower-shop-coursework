#ifndef PERSON_H
#define PERSON_H

#include <string>

class Person {
protected:
    std::string lastName;
    std::string firstName;
    std::string middleName;
    std::string phone;

public:
    Person(std::string lastName,
           std::string firstName,
           std::string middleName,
           std::string phone);
    virtual ~Person() = default;

    [[nodiscard]] const std::string& getLastName() const;
    [[nodiscard]] const std::string& getFirstName() const;
    [[nodiscard]] const std::string& getMiddleName() const;
    [[nodiscard]] const std::string& getPhone() const;
    [[nodiscard]] std::string getFullName() const;

    void setLastName(std::string newLastName);
    void setFirstName(std::string newFirstName);
    void setMiddleName(std::string newMiddleName);
    void setPhone(std::string newPhone);
};

#endif
