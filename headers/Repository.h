#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

template <typename T>
class Repository {
private:
    std::vector<T> items;

public:
    void add(const T& item) {
        items.push_back(item);
    }

    void add(T&& item) {
        items.push_back(std::move(item));
    }

    template <typename... Args>
    T& emplace(Args&&... args) {
        return items.emplace_back(std::forward<Args>(args)...);
    }

    [[nodiscard]] const std::vector<T>& getItems() const {
        return items;
    }

    [[nodiscard]] std::vector<T>& getItemsMutable() {
        return items;
    }

    [[nodiscard]] size_t size() const {
        return items.size();
    }

    [[nodiscard]] bool empty() const {
        return items.empty();
    }

    [[nodiscard]] T& front() {
        return items.front();
    }

    [[nodiscard]] const T& front() const {
        return items.front();
    }

    void clear() {
        items.clear();
    }

    auto begin() { return items.begin(); }
    auto end() { return items.end(); }
    [[nodiscard]] auto begin() const { return items.begin(); }
    [[nodiscard]] auto end() const { return items.end(); }

    template <typename Predicate>
    [[nodiscard]] T* findIf(Predicate pred) {
        auto it = std::find_if(items.begin(), items.end(), pred);
        return it != items.end() ? &(*it) : nullptr;
    }

    template <typename Predicate>
    [[nodiscard]] const T* findIf(Predicate pred) const {
        auto it = std::find_if(items.begin(), items.end(), pred);
        return it != items.end() ? &(*it) : nullptr;
    }

    template <typename Predicate>
    bool removeIf(Predicate pred) {
        auto it = std::find_if(items.begin(), items.end(), pred);
        if (it == items.end()) {
            return false;
        }
        items.erase(it);
        return true;
    }

    template <typename Predicate>
    [[nodiscard]] std::vector<T> filter(Predicate pred) const {
        std::vector<T> result;
        for (const auto& item : items) {
            if (pred(item)) {
                result.push_back(item);
            }
        }
        return result;
    }
};

#endif
