#include "api.hpp"
#include "display.hpp"
#include "stock.hpp"
#include "logger.hpp"
#include "watchlist_manager.hpp"
#include "alert_manager.hpp"

#include <iostream>
#include <algorithm>
#include <thread>
#include <mutex>
#include <map>
#include <memory>
#include <chrono>
#include <sstream>
#include <vector>
#include <csignal>
#include <cctype>
#include <atomic>

std::mutex price_mutex;
std::map<std::string, std::unique_ptr<Stock>> stockPrices;
std::shared_ptr<Logger> logger = std::make_shared<Logger>("data/stock_log.csv");
WatchlistManager manager;
std::unique_ptr<AlertManager> alertManager;

std::atomic<bool> keepRunning(true);
std::atomic<bool> inWatchMode(false);
std::string currentUser;  // 👤 Used for alert lookup from display thread

// Ctrl+C Handler
void signalHandler(int signum) {
    std::cout << "\n[🛑] Terminating...\n";
    keepRunning = false;
    inWatchMode = false;
    std::cin.clear();  // Unblock cin.get()
}

// Fetch stock prices + check alerts
void fetchLoop(const std::string& symbol, bool logToCSV = true) {
    while (keepRunning && inWatchMode) {
        std::string priceStr = fetchStockPrice(symbol);
        try {
            float price = std::stof(priceStr);
            {
                std::lock_guard<std::mutex> lock(price_mutex);
                if (stockPrices.find(symbol) == stockPrices.end()) {
                    stockPrices[symbol] = std::make_unique<Stock>(symbol, price);
                } else {
                    stockPrices[symbol]->price = price;
                }
            }

            if (logToCSV)
                logger->log(symbol, price);
            else
                std::cout << "[LOOKUP] " << symbol << " = $" << price << std::endl;

            // 🚨 Check alerts
            if (alertManager) {
                alertManager->checkAndTrigger(currentUser, symbol, price);
            }
        } catch (...) {
            std::cerr << "[⚠️] Error parsing price for " << symbol << "\n";
        }

        std::this_thread::sleep_for(std::chrono::seconds(10));
    }
}

// Split comma-separated symbols
std::vector<std::string> parseSymbols(const std::string& input) {
    std::vector<std::string> symbols;
    std::istringstream stream(input);
    std::string symbol;
    while (std::getline(stream, symbol, ',')) {
        symbol.erase(std::remove_if(symbol.begin(), symbol.end(), ::isspace), symbol.end());
        if (!symbol.empty()) {
            symbols.push_back(symbol);
        }
    }
    return symbols;
}

// Lookup mode
void runLookupLoop(const std::vector<std::string>& symbols) {
    std::cout << "[🔍] Lookup Mode - Updating every 10s\n";
    inWatchMode = true;

    std::vector<std::thread> threads;
    for (const auto& sym : symbols) {
        threads.emplace_back(fetchLoop, sym, false);
    }

    std::thread disp(displayLoop);
    for (auto& t : threads) t.join();
    disp.join();
}

int main() {
    std::signal(SIGINT, signalHandler);

    std::string mode;
    std::cout << "Mode (watch/lookup): ";
    std::getline(std::cin, mode);

    if (mode == "lookup") {
        std::string input;
        std::cout << "Enter stock symbols (comma-separated): ";
        std::getline(std::cin, input);
        std::vector<std::string> symbols = parseSymbols(input);
        runLookupLoop(symbols);
        return 0;
    }

    // Watch mode
    std::cout << "Enter username: ";
    std::getline(std::cin, currentUser);
    alertManager = std::make_unique<AlertManager>();
    alertManager->load(currentUser);

    std::string command;
    while (keepRunning) {
        std::cout << "\n[Commands: add <symbol>, remove <symbol>, alert <symbol> <price>, remove_alert <symbol>, list_alerts, watch, exit]\n> ";
        std::getline(std::cin, command);

        if (command.rfind("add ", 0) == 0) {
            std::string symbolsStr = command.substr(4);
            for (const auto& sym : parseSymbols(symbolsStr)) {
                manager.addStock(currentUser, sym);
            }
        } else if (command.rfind("remove ", 0) == 0) {
            std::string symbolsStr = command.substr(7);
            for (const auto& sym : parseSymbols(symbolsStr)) {
                manager.removeStock(currentUser, sym);
            }
        } else if (command.rfind("alert ", 0) == 0) {
            std::istringstream ss(command.substr(6));
            std::string symbol;
            float target;
            if (ss >> symbol >> target) {
                alertManager->setAlert(currentUser, symbol, target);
            } else {
                std::cout << "[❌] Usage: alert <symbol> <price>\n";
            }
        } else if (command.rfind("remove_alert ", 0) == 0) {
            std::string symbol = command.substr(13);
            alertManager->removeAlert(currentUser, symbol);
        } else if (command == "list_alerts") {
            alertManager->listAlerts(currentUser);
        } else if (command == "watch") {
            std::vector<std::string> watchlist = manager.getWatchlist(currentUser);
            if (watchlist.empty()) {
                std::cout << "[ℹ️] Watchlist is empty.\n";
                continue;
            }

            stockPrices.clear();
            inWatchMode = true;

            std::vector<std::thread> threads;
            for (const auto& sym : watchlist) {
                threads.emplace_back(fetchLoop, sym, true);
            }

            std::thread disp(displayLoop);
            for (auto& t : threads) t.detach();
            disp.detach();

            std::cout << "[👀] Watching. Press ENTER or Ctrl+C to exit watch mode...\n";
            std::cin.get();  // Wait for user input or Ctrl+C

            inWatchMode = false;
        } else if (command == "exit") {
            keepRunning = false;
            break;
        } else {
            std::cout << "[❓] Unknown command.\n";
        }
    }

    return 0;
}

