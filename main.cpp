#include "market_data/market_data.h"
#include "order_repository/order_repository.h"
#include "risk-manager/risk_manager.h"
#include "portfolio/portfolio.h"
#include "execution_engine/execution_engine.h"
#include "trading_system.h"

#include <functional>
#include <print>

int main() {
    MarketData market_data;
    SimpleRiskManager risk_manager(10, 10); 
    OrderRepository order_repository; 
    ExecutionEngine execution_engine;
    Portfolio portfolio; 

    TradingSystem trading_system(market_data, execution_engine, order_repository, execution_engine, portfolio); 

}