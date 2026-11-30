#include <unordered_map>
#include "../market_data/market_data.h"
#include "../order_repository/order_repository.h"
#include "../trading_system.h"

struct Fill {
    std::string symbol;
    Side side; 
    Price price; 
    Quantity quantity;
    OrderId orderid; 
    int quote_sequence; 
};

class ExecutionEngine {
    public:
        bool addQuote(const Quote& quote) {
            std::string symbol = quote.symbol; 
            if (cache.contains(symbol) && cache[symbol].sequence >= quote.sequence)
                return false;      
            if (!validateQuote(quote))
                return false; 
            
            cache[symbol] = quote; 
            return true; 
        }
        std::optional<Fill> fill(const Order& order) {
            std::string symbol = order.symbol; 
            if (!cache.contains(symbol)) 
                return std::nullopt; 

            if (order.side == Side::BUY && order.price >= cache[symbol].ask) {
                return Fill{symbol, Side::BUY, cache[symbol].ask, order.quantity, order.order_id, cache[symbol].sequence}; 
            }
            if (order.side == Side::SELL && order.price <= cache[symbol].bid) {
                return Fill{symbol, Side::SELL, cache[symbol].bid, order.quantity, order.order_id, cache[symbol].sequence}; 
            }

            return std::nullopt; 
        }
    private:
        bool validateQuote(const Quote& quote) {
            if (quote.bid == std::numeric_limits<Price>::infinity() || quote.bid <= 0)
                return false; 
            if (quote.ask == std::numeric_limits<Price>::infinity() || quote.ask <= 0)
                return false; 
            if (quote.bid > quote.ask)
                return false; 
            if (quote.symbol == "")
                return false; 

            return true; 
        }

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