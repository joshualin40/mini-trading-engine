#include "market_data.h"

void MarketData::publish(const Quote& quote) {
    std::unordered_map<SubscriberId, CallBackPtr> functionsSafeCopy; 
    {
        std::lock_guard lock(m_mutex); 
        functionsSafeCopy = functions; 
    }
    // iterate over functions, call all functions with the quote
    for (auto it = functionsSafeCopy.begin(); it != functionsSafeCopy.end(); ++it) {
        (*(*it).second)(quote); 
    }
} 

int MarketData::subscribe(CallBack func) { 
    if (func == nullptr) 
        throw std::invalid_argument("Invalid Subscriber");
    
    std::lock_guard lock(m_mutex); 
    if (id_counter == std::numeric_limits<SubscriberId>::max())
        throw std::runtime_error("Subscribers is full"); 
    // returning an ID and publish(Quote). Support multiple lambda subscribers.
    functions[id_counter] = std::make_shared<CallBack>(std::move(func)); // make a copy
    
    return id_counter++; 
}

void MarketData::unsubscribe(CallBack func) {
}

