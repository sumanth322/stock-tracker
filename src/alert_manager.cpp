#include "alert_manager.hpp"
#include "stock.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <unistd.h>  // access()
#include <cstdlib>   // system()

using json = nlohmann::json;

void AlertManager::load(const std::string& user) {
    std::lock_guard<std::mutex> lock(alertMutex);
    alerts[user].clear();
    std::string filename = "data/alerts_" + user + ".json";

    if (access(filename.c_str(), F_OK) != 0) return;

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[⚠️] Failed to open alert file for " << user << "\n";
        return;
    }

    try {
        json j;
        file >> j;
        for (auto& [symbol, threshold] : j.items()) {
            alerts[user][symbol] = threshold;
        }
    } catch (...) {
        std::cerr << "[⚠️] Failed to parse alert file for " << user << "\n";
    }
}

void AlertManager::save(const std::string& user) {
    std::lock_guard<std::mutex> lock(alertMutex);
    std::string filename = "data/alerts_" + user + ".json";

    json j;
    for (const auto& [symbol, threshold] : alerts[user]) {
        j[symbol] = threshold;
    }

    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[⚠️] Failed to write alert file for " << user << "\n";
        return;
    }

    file << j.dump(4);
}

void AlertManager::setAlert(const std::string& user, const std::string& symbol, float threshold) {
    std::lock_guard<std::mutex> lock(alertMutex);
    alerts[user][symbol] = threshold;
    save(user);
    std::cout << "[🔔] Alert set for " << symbol << " at $" << threshold << "\n";
}

void AlertManager::removeAlert(const std::string& user, const std::string& symbol) {
    std::lock_guard<std::mutex> lock(alertMutex);
    if (alerts[user].erase(symbol)) {
        save(user);
        std::cout << "[❌] Alert removed for " << symbol << "\n";
    } else {
        std::cout << "[ℹ️] No alert set for " << symbol << "\n";
    }
}

void AlertManager::listAlerts(const std::string& user) {
    std::lock_guard<std::mutex> lock(alertMutex);
    if (alerts[user].empty()) {
        std::cout << "[ℹ️] No alerts set.\n";
        return;
    }
    std::cout << "\n[📢] Alerts for " << user << ":\n";
    for (const auto& [symbol, threshold] : alerts[user]) {
        std::cout << "  - " << symbol << " ≥ $" << threshold << "\n";
    }
}

void AlertManager::checkAndTrigger(const std::string& user, const std::string& symbol, float price) {
    std::lock_guard<std::mutex> lock(alertMutex);
    auto it = alerts[user].find(symbol);
    if (it != alerts[user].end()) {
        float threshold = it->second;
        if (price >= threshold) {
            std::cout << "[🚨] ALERT: " << symbol << " reached $" << price << " (threshold: $" << threshold << ")\n";
            playSound();
            alerts[user].erase(it);  // Remove triggered alert
            save(user);
        }
    }
}

void checkAndTriggerAlerts(const std::string& user, const std::map<std::string, std::unique_ptr<Stock>>& stockPrices) {
    AlertManager manager;
    manager.load(user);
    for (const auto& [symbol, stock] : stockPrices) {
        manager.checkAndTrigger(user, symbol, stock->price);
    }
}

void AlertManager::playSound() {
    if (access("sound/alert.wav", F_OK) == 0) {
        system("aplay -q sound/alert.wav &");
    } else {
        std::cerr << "[⚠️] Alert sound file not found.\n";
    }
}

