#pragma once

#include <string> 
#include <list> 
#include <unordered_map> 
#include <functional>
#include <print> 
#include <mutex> 
#include <memory> 

#include "../order_repository/order_repository.h"

struct Quote {
    std::string symbol;
    Price bid; 
    Price ask; 
    int sequence; // ID  
};

class MarketData {
    public: 
        using CallBack = std::function<void (const Quote&)>; 
        using CallBackPtr = std::shared_ptr<CallBack>;
        using SubscriberId = size_t; 

        void publish(const Quote& quote); 
        int subscribe(CallBack func); 
        void unsubscribe(CallBack func);

    private:
        std::list<Quote> quotes;
        std::unordered_map<SubscriberId, CallBackPtr> functions; 
        SubscriberId id_counter = 0; 
        std::mutex m_mutex; 
};