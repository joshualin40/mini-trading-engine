#pragma once 

#include "risk-manager/risk_manager.h"
#include "execution_engine/execution_engine.h"
#include "market_data/market_data.h"
#include "order_repository/order_repository.h"
#include "portfolio/portfolio.h"
#include <print> 

class TradingSystem {
    public: 
        TradingSystem(IRiskManager* riskmanager): m_riskManager(riskmanager) 
        {
            if (!riskmanager)
                throw std::invalid_argument("Risk Manager is not Valid"); 

            m_marketData.subscribe(([this](const Quote& quote) { return this->m_executionEngine.addQuote(quote); }));
        }
        
        TradingSystem(const TradingSystem& other) = delete; 
        TradingSystem& operator=(const TradingSystem& other) = delete; 

        ~TradingSystem() {}


        std::optional<Fill> place(const Order& order) {
            if (!m_riskManager->approve(order))
                return std::nullopt; 
            
            auto fill = m_executionEngine.execute(order);
            if (!fill.has_value()) {
                m_orderRepository.insert(order);
                return std::nullopt;
            } 

            m_portfolio.applyFill(fill.value());

            return fill;
        }

        void publish(const Quote& quote) {
            m_marketData.publish(quote);
        }
    private:
        MarketData m_marketData; 
        OrderRepository m_orderRepository; 
        std::unique_ptr<IRiskManager> m_riskManager; 
        ExecutionEngine m_executionEngine; 
        Portfolio m_portfolio; 
}; 