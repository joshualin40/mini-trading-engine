#pragma once

#include "../order_repository/order_repository.h"
#include "../execution_engine/execution_engine.h"

using CashFlow = int64_t; 

struct Position {
    Quantity quantity;
    CashFlow cash_flow; 
};

class Portfolio {
    public: 
        bool applyFill(Fill fill) {
            if (!fill.isValid())
                return false; 
            
            char sign = fill.side == Side::BUY ? 1: -1; 

            if (!m_positions.contains(fill.symbol))
                m_positions[fill.symbol] = Position{0,0}; 

            auto& position = m_positions[fill.symbol]; 
        
            if (fill.side == Side::BUY) {
                if (((position.quantity >= 0) && (std::numeric_limits<Quantity>::max() - position.quantity < fill.quantity)) || 
                    ((position.cash_flow <= 0) && (position.cash_flow + std::numeric_limits<CashFlow>::max() / fill.price < fill.quantity)) ||
                    (m_total_cash <= 0 && (m_total_cash + std::numeric_limits<CashFlow>::max()) / fill.price < fill.quantity))
                    return false; 
            }
            else {
                if ((position.quantity <= 0 && position.quantity + std::numeric_limits<Quantity>::max() < fill.quantity) ||
                    (position.cash_flow >= 0 && (std::numeric_limits<CashFlow>::max() - position.cash_flow) / fill.price < fill.quantity) || 
                    (m_total_cash >= 0 && (std::numeric_limits<CashFlow>::max() - m_total_cash) / fill.price < fill.quantity))
                    return false; 
            }

            position.quantity   += fill.quantity * sign; 
            position.cash_flow  -= fill.quantity * fill.price * sign; 
            m_total_cash        -= fill.quantity * fill.price * sign;

            return true; 
        }
        std::optional<Position> getPosition(std::string symbol) const {
            auto it = m_positions.find(symbol); 
            if (it == m_positions.end())
                return std::nullopt;
            
            return it->second; 
        }
        CashFlow getTotalCash() const {
            return m_total_cash;
        }
    private:
        CashFlow m_total_cash{}; 
        std::unordered_map<std::string, Position> m_positions; 
};