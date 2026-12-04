#pragma once 

#include <unordered_map>
#include "../market_data/market_data.h"
#include "../order_repository/order_repository.h"

struct Fill {
    std::string symbol;
    Side side; 
    Price price; 
    Quantity quantity;
    OrderId orderid; 
    int quote_sequence; 

    bool isValid() const {
        if (symbol.empty() ||
            side == Side::INVALID || 
            price > std::numeric_limits<Price>::max() || 
            price <= 0 || 
            quantity > std::numeric_limits<Quantity>::max() ||
            quantity <= 0)
                return false; 
                
        return true; 
    }
};

class ExecutionEngine {
    public:
        bool addQuote(const Quote& quote) {
            if (    quote.bid == std::numeric_limits<Price>::max() || quote.bid <= 0
                ||  quote.ask == std::numeric_limits<Price>::max() || quote.ask <= 0
                ||  quote.bid > quote.ask
                ||  quote.symbol.empty())
                return false; 

            std::string symbol = quote.symbol; 
            if (cache.contains(symbol) && cache[symbol].sequence >= quote.sequence)
                return false;      
            
            cache[symbol] = quote; 
            return true; 
        }
        std::optional<Fill> execute(const Order& order) {
            std::string symbol = order.symbol; 
            if (!cache.contains(symbol)) 
                return std::nullopt; 

            Price executePrice = order.side == Side::BUY ? cache[symbol].ask : cache[symbol].bid; 
            if ((order.side == Side::BUY && order.price < executePrice) || 
                (order.side == Side::SELL && order.price > executePrice))
                return std::nullopt; 
            
            return Fill(symbol, order.side, executePrice, order.quantity, order.order_id, cache[symbol].sequence); 
        }
    private:
        std::unordered_map<std::string, Quote> cache;
};

/*
struct Quote {
    std::string symbol;
    Price bid; 
    Price ask; 
    int sequence; // ID  
};
*/