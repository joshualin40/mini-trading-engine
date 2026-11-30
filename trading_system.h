#include "risk-manager/risk_manager.h"
#include <print> 

class TradingSystem {
    public: 
        TradingSystem(const SimpleRiskManager& riskmanager): 
            m_riskManager(std::make_unique<SimpleRiskManager>(riskmanager)) {}

        TradingSystem(const FakeRiskManager& riskmanager): 
            m_riskManager(std::make_unique<FakeRiskManager>(riskmanager)) {}

        TradingSystem(SimpleRiskManager* riskmanager):
            m_riskManager(riskmanager) {}
        
        TradingSystem(FakeRiskManager* riskmanager):
            m_riskManager(riskmanager) {}
        
        ~TradingSystem() {}

        // TradingSystem(SimpleRiskManager&& riskmanager):
        //     m_riskManager(riskmanager) {}

        bool submit(const Order& order) {
            return m_riskManager->approve(order); 
        }
    private:
        std::unique_ptr<IRiskManager> m_riskManager; 
}; 