#include "display.hpp"
#include "stock.hpp"
#include "alert_manager.hpp"

#include <iostream>
#include <thread>
#include <chrono>
#include <mutex>
#include <map>
#include <atomic>

extern std::mutex price_mutex;
extern std::map<std::string, std::unique_ptr<Stock>> stockPrices;
extern std::atomic<bool> keepRunning;
extern std::atomic<bool> inWatchMode;
extern std::string currentUser;

void displayLoop() {
    while (keepRunning && inWatchMode) {
        std::this_thread::sleep_for(std::chrono::seconds(10));

        std::lock_guard<std::mutex> lock(price_mutex);

#ifdef _WIN32
        system("cls");
#else
        system("clear");
#endif

        std::cout << "=== Stock Prices ===\n";
        for (const auto& pair : stockPrices) {
            if (pair.second) {
                std::cout << pair.first << " = $" << pair.second->price << "\n";
            }
        }
        std::cout << "====================\n";

        checkAndTriggerAlerts(currentUser, stockPrices);
    }
}

