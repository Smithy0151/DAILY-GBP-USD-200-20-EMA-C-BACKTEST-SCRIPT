#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

// Candle struct
struct Candle {
    std::string time;
    double open;
    double high;
    double low;
    double close;
    long long volume;
};

// Trade struct
struct Trade {
    std::string time;
    std::string direction;
    double entry;
    double stopLoss;
    double takeProfit;
    double exitPrice;
    double profitLoss;
    double balanceAfter;
};

// Load CSV
std::vector<Candle> loadData(const std::string& filename) {
    std::ifstream iFile(filename);
    if (!iFile.is_open()) throw std::runtime_error("Error opening file!");

    std::vector<Candle> candles;
    std::string line;
    std::getline(iFile, line); // skip header

    while (std::getline(iFile, line)) {
        std::stringstream ss(line);
        std::string date, hour;
        Candle c;
        ss >> date >> hour;
        c.time = date + " " + hour;
        ss >> c.open >> c.high >> c.low >> c.close >> c.volume;
        candles.push_back(c);
    }

    return candles;
}

// EMA calculation
std::vector<double> calcEMA(const std::vector<double>& prices, int period) {
    std::vector<double> ema(prices.size(), 0.0);
    double multiplier = 2.0 / (period + 1);
    double sum = 0.0;
    for (int i = 0; i < period; ++i) sum += prices[i];
    ema[period - 1] = sum / period;

    for (size_t i = period; i < prices.size(); ++i)
        ema[i] = (prices[i] - ema[i - 1]) * multiplier + ema[i - 1];

    return ema;
}

// Save trades CSV
void saveTrades(const std::vector<Trade>& trades, const std::string& filename) {
    std::ofstream oFile(filename);
    oFile << "Time,Direction,Entry,StopLoss,TakeProfit,Exit,ProfitLoss,Balance\n";
    for (const auto& t : trades)
        oFile << t.time << "," << t.direction << "," << t.entry << ","
              << t.stopLoss << "," << t.takeProfit << "," << t.exitPrice
              << "," << t.profitLoss << "," << t.balanceAfter << "\n";
}

// Save equity curve CSV
void saveEquityCurve(const std::vector<std::pair<std::string,double>>& equity, const std::string& filename) {
    std::ofstream oFile(filename);
    oFile << "Time,Balance\n";
    for (const auto& e : equity)
        oFile << e.first << "," << e.second << "\n";
}

// Compute max drawdown
double computeMaxDrawdown(const std::vector<std::pair<std::string,double>>& equity) {
    double peak = equity.front().second;
    double maxDD = 0.0;

    for (auto& e : equity) {
        if (e.second > peak) peak = e.second;
        double dd = (peak - e.second) / peak;
        if (dd > maxDD) maxDD = dd;
    }
    return maxDD * 100.0; // return % drawdown
}

// Backtest function
void backtest(const std::vector<Candle>& candles, double initialBalance = 10000.0) {
    std::vector<double> closes;
    for (auto& c : candles) closes.push_back(c.close);

    auto ema20 = calcEMA(closes, 20);
    auto ema200 = calcEMA(closes, 200);

    double balance = initialBalance;
    bool inTrade = false;
    int position = 0;
    double entryPrice = 0.0, stopLoss = 0.0, takeProfit = 0.0, units = 0.0;

    double pipSize = 0.0001;
    double pipValuePerLot = 10.0;
    std::vector<Trade> trades;
    std::vector<std::pair<std::string,double>> equityCurve;

    for (size_t i = 201; i < candles.size(); ++i) {
        const Candle& prev = candles[i-1];
        const Candle& c = candles[i];

        equityCurve.push_back({c.time, balance});

        if (inTrade) {
            if (position == 1) { // Long
                if (c.low <= stopLoss) {
                    double pl = (stopLoss - entryPrice) * units;
                    balance += pl;
                    trades.push_back({c.time, "LONG", entryPrice, stopLoss, takeProfit, stopLoss, pl, balance});
                    inTrade = false;
                } else if (c.high >= takeProfit) {
                    double pl = (takeProfit - entryPrice) * units;
                    balance += pl;
                    trades.push_back({c.time, "LONG", entryPrice, stopLoss, takeProfit, takeProfit, pl, balance});
                    inTrade = false;
                }
            } else if (position == -1) { // Short
                if (c.high >= stopLoss) {
                    double pl = (entryPrice - stopLoss) * units;
                    balance += pl;
                    trades.push_back({c.time, "SHORT", entryPrice, stopLoss, takeProfit, stopLoss, pl, balance});
                    inTrade = false;
                } else if (c.low <= takeProfit) {
                    double pl = (entryPrice - takeProfit) * units;
                    balance += pl;
                    trades.push_back({c.time, "SHORT", entryPrice, stopLoss, takeProfit, takeProfit, pl, balance});
                    inTrade = false;
                }
            }
        }

        if (!inTrade) {
            if (c.close > ema20[i] && c.close > ema200[i] && c.close > c.open) { // Long entry
                entryPrice = prev.high;
                stopLoss = prev.low;
                double risk = entryPrice - stopLoss;
                if (risk <= 0) continue;
                double riskPips = risk / pipSize;
                double riskAmount = balance * 0.02;
                double riskPerLot = riskPips * pipValuePerLot;
                double lotSize = riskAmount / riskPerLot;
                units = lotSize * 100000;
                takeProfit = entryPrice + risk;
                inTrade = true;
                position = 1;
            } else if (c.close < ema20[i] && c.close < ema200[i] && c.close < c.open) { // Short entry
                entryPrice = prev.low;
                stopLoss = prev.high;
                double risk = stopLoss - entryPrice;
                if (risk <= 0) continue;
                double riskPips = risk / pipSize;
                double riskAmount = balance * 0.02;
                double riskPerLot = riskPips * pipValuePerLot;
                double lotSize = riskAmount / riskPerLot;
                units = lotSize * 100000;
                takeProfit = entryPrice - risk;
                inTrade = true;
                position = -1;
            }
        }
    }

    double maxDrawdown = computeMaxDrawdown(equityCurve);

    std::cout << "Final Balance: " << balance << std::endl;
    std::cout << "Net P/L: " << (balance - initialBalance) << std::endl;
    std::cout << "Max Drawdown: " << maxDrawdown << " %" << std::endl;

    saveTrades(trades, "trades.csv");
    saveEquityCurve(equityCurve, "equity_curve.csv");
    std::cout << "Trades saved to trades.csv, equity curve saved to equity_curve.csv." << std::endl;
}

int main() {
    try {
        auto candles = loadData("GBPUSD1440.csv");
        std::cout << "Loaded " << candles.size() << " candles." << std::endl;
        backtest(candles);
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
    }
    return 0;
}
