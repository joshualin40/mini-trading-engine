#pragma once

#include <list>
#include <string>
#include <exception>
#include <unordered_map>
#include <cstdint>
#include <optional>
#include <mutex> 

using OrderId   = uint64_t;
using Quantity  = int64_t;
using Price     = int64_t;

enum class Side
{
    INVALID,
    BUY,
    SELL
};

enum class Type 
{
    INVALID,
    LIMIT,
    MARKET
}; 

struct Order
{
    OrderId order_id;
    std::string symbol;
    Side side;
    Price price;
    Quantity quantity;
    Type type; 

    Order(OrderId order_id_, const std::string symbol_, Side side_, Price price_, Quantity quantity_, Type type_ = Type::LIMIT)
        : order_id(order_id_)
        , symbol(symbol_)
        , side(side_)
        , price(price_)
        , quantity(quantity_)
        , type(type_) {}

    Order(const Order &other) = default; 
    Order &operator=(Order &other) = default; 
    
    Order(Order &&other) noexcept = default;
    Order &operator=(Order &&other) noexcept = default; 

    bool operator==(const Order &other) const = default;

    bool isValid() const {
        if (symbol == "" || 
            order_id <= 0 || 
            price < 0 || 
            quantity < 0)
            return false;
        
        return true; 
    }
};

using OrderIterator = std::list<Order>::iterator;
using OptionalOrderIterator = std::optional<OrderIterator>;

class OrderRepository
{
public:
    bool insert(const Order &order);
    OptionalOrderIterator find(OrderId orderid) const;
    bool erase(OrderId orderid);
    std::list<Order> all() const;
    std::size_t size() const {
        std::lock_guard lock(m_mutex); 
        return m_size; 
    }

private:
    std::list<Order> m_storage{};
    std::unordered_map<OrderId, OrderIterator> m_lookup{}; // map OrderId to to list iterator
    std::size_t m_size{};
    mutable std::mutex m_mutex{}; 
};
