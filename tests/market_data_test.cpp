#include <gtest/gtest.h>
#include "../market_data/market_data.h"
#include <print>
#include <thread> 
#include <latch> 

TEST(market_data_test, test_subscribe) {
    MarketData md; 
    std::vector<int> called(2, 0); 
    auto myFunc = [&](const Quote&) {
        std::print("Got Quote"); 
         called[0]++;
    };
    auto myFunc2 = [&](const Quote&) {
        std::print("Got Quote 2");
        called[1]++;
    };
    
    ASSERT_EQ(md.subscribe(myFunc), 0); 
    ASSERT_EQ(md.subscribe(myFunc2), 1); 

    md.publish(Quote("APPL", 2, 3, 0));
    EXPECT_EQ(called[0], 1);
    EXPECT_EQ(called[1], 1); 

    EXPECT_THROW(md.subscribe(nullptr), std::invalid_argument);
    md.publish(Quote("APPL", 4, 5, 1));

    EXPECT_EQ(called[0], 2);
    EXPECT_EQ(called[1], 2); 
}

TEST(market_data_test, parallel_subscribe) {
    MarketData md;
    std::latch latch(2); 
    int counter1 = 0; 
    std::thread t1([&]{
        latch.arrive_and_wait(); 
        for (int i = 0; i < 5; ++i) {
            md.subscribe([&](const Quote&){
                counter1++; 
            });
        }
    });
    int counter2 = 0;
    std::thread t2([&]{
        latch.arrive_and_wait(); 
        for (int i = 0; i < 5; ++i) {
            md.subscribe([&](const Quote&) {
                counter2++; 
            });
        }
    });

    t1.join();
    t2.join(); 
    md.publish(Quote()); 
    EXPECT_EQ(counter1, 5);
    EXPECT_EQ(counter2, 5);
}

TEST(market_data_test, parallel_publish) {
    MarketData md; 
    int counter = 0; 
    auto subscriber1 = [&](const Quote&) {
        counter++;
    };
    auto subscriber2 = [&](const Quote&) {
        counter++; 
        if (counter == 1)
            md.subscribe(subscriber1); 
    };
    md.subscribe(subscriber2); 
    md.publish(Quote{});
    md.publish(Quote{});
    EXPECT_EQ(counter, 3); 
}