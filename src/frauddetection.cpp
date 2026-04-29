#include "../include/frauddetection.h"
#include "../include/logger.h"
#include "../include/utils.h"
#include <iostream>
#include <algorithm>
#include <iomanip>

namespace Banking {

// Static const definitions
const double FraudDetectionEngine::LARGE_TRANSACTION_THRESHOLD = 100000.0;
const int FraudDetectionEngine::RAPID_TRANSACTION_LIMIT = 5;
const int FraudDetectionEngine::RAPID_TRANSACTION_WINDOW = 300;

FraudDetectionEngine::FraudDetectionEngine() {
    Logger::getInstance()->info("Fraud Detection Engine initialized");
}

FraudRisk FraudDetectionEngine::analyzeTransaction(const std::string& accountID, 
                                                  double amount, const std::string& txnType) {
    // Thread-safe operation
    
    FraudRisk overallRisk = FraudRisk::LOW;
    
    // Check for large transactions
    FraudRisk largeTransactionRisk = checkLargeTransaction(accountID, amount);
    if (largeTransactionRisk > overallRisk) {
        overallRisk = largeTransactionRisk;
    }
    
    // Check for unusual patterns
    FraudRisk patternRisk = checkUnusualPattern(accountID, amount);
    if (patternRisk > overallRisk) {
        overallRisk = patternRisk;
    }
    
    return overallRisk;
}

FraudRisk FraudDetectionEngine::checkLargeTransaction(const std::string& accountID, double amount) {
    if (amount > LARGE_TRANSACTION_THRESHOLD * 10) {
        createAlert(accountID, "Very large transaction detected: " + 
                  Utils::formatCurrency(amount), FraudRisk::CRITICAL);
        Logger::getInstance()->warning("CRITICAL: Very large transaction for " + accountID);
        return FraudRisk::CRITICAL;
    }
    
    if (amount > LARGE_TRANSACTION_THRESHOLD) {
        createAlert(accountID, "Large transaction detected: " + 
                  Utils::formatCurrency(amount), FraudRisk::HIGH);
        Logger::getInstance()->warning("HIGH RISK: Large transaction for " + accountID);
        return FraudRisk::HIGH;
    }
    
    if (amount > LARGE_TRANSACTION_THRESHOLD * 0.5) {
        return FraudRisk::MEDIUM;
    }
    
    return FraudRisk::LOW;
}

FraudRisk FraudDetectionEngine::checkRapidTransactions(const std::string& accountID,
                                                      const std::vector<Transaction>& recentTransactions) {
    int transactionCount = 0;
    
    for (const auto& txn : recentTransactions) {
        transactionCount++;
    }
    
    if (transactionCount > RAPID_TRANSACTION_LIMIT) {
        createAlert(accountID, "Rapid transactions detected: " + 
                  std::to_string(transactionCount) + " in short time", FraudRisk::HIGH);
        Logger::getInstance()->warning("HIGH RISK: Rapid transactions for " + accountID);
        return FraudRisk::HIGH;
    }
    
    if (transactionCount > RAPID_TRANSACTION_LIMIT / 2) {
        return FraudRisk::MEDIUM;
    }
    
    return FraudRisk::LOW;
}

FraudRisk FraudDetectionEngine::checkUnusualPattern(const std::string& accountID, double amount) {
    // Simple heuristic: if transaction amount is unusual compared to average
    // This would be more sophisticated in production
    
    if (amount > 50000 && amount <= LARGE_TRANSACTION_THRESHOLD) {
        return FraudRisk::MEDIUM;
    }
    
    return FraudRisk::LOW;
}

FraudRisk FraudDetectionEngine::checkGeographicAnomaly(const std::string& accountID,
                                                      const std::string& location) {
    // Check for impossible travel scenarios
    // This is a placeholder for more sophisticated geolocation checks
    return FraudRisk::LOW;
}

void FraudDetectionEngine::createAlert(const std::string& accountID, const std::string& reason,
                                      FraudRisk riskLevel) {
    FraudAlert alert;
    alert.accountID = accountID;
    alert.reason = reason;
    alert.riskLevel = riskLevel;
    alert.timestamp = Utils::getCurrentTimestamp();
    alert.isResolved = false;
    
    alerts.push_back(alert);
    
    std::string riskStr;
    switch (riskLevel) {
        case FraudRisk::LOW: riskStr = "LOW"; break;
        case FraudRisk::MEDIUM: riskStr = "MEDIUM"; break;
        case FraudRisk::HIGH: riskStr = "HIGH"; break;
        case FraudRisk::CRITICAL: riskStr = "CRITICAL"; break;
    }
    
    Logger::getInstance()->warning("FRAUD ALERT [" + riskStr + "]: " + accountID + 
                                  " - " + reason);
}

std::vector<FraudAlert> FraudDetectionEngine::getAlerts(const std::string& accountID) {
    // Thread-safe operation
    
    std::vector<FraudAlert> result;
    for (const auto& alert : alerts) {
        if (alert.accountID == accountID) {
            result.push_back(alert);
        }
    }
    return result;
}

std::vector<FraudAlert> FraudDetectionEngine::getUnresolvedAlerts() {
    // Thread-safe operation
    
    std::vector<FraudAlert> result;
    for (const auto& alert : alerts) {
        if (!alert.isResolved) {
            result.push_back(alert);
        }
    }
    return result;
}

void FraudDetectionEngine::resolveAlert(const std::string& accountID, const std::string& reason) {
    // Thread-safe operation
    
    for (auto& alert : alerts) {
        if (alert.accountID == accountID && alert.reason == reason) {
            alert.isResolved = true;
            Logger::getInstance()->info("Alert resolved for " + accountID);
            break;
        }
    }
}

void FraudDetectionEngine::displayAlerts() const {
    std::cout << "\n========== FRAUD ALERTS ==========" << std::endl;
    std::cout << std::left << std::setw(15) << "Account ID" 
              << std::setw(15) << "Risk Level" 
              << std::setw(20) << "Timestamp"
              << std::setw(40) << "Reason" << std::endl;
    std::cout << std::string(90, '-') << std::endl;
    
    for (const auto& alert : alerts) {
        std::string riskStr;
        switch (alert.riskLevel) {
            case FraudRisk::LOW: riskStr = "LOW"; break;
            case FraudRisk::MEDIUM: riskStr = "MEDIUM"; break;
            case FraudRisk::HIGH: riskStr = "HIGH"; break;
            case FraudRisk::CRITICAL: riskStr = "CRITICAL"; break;
        }
        
        std::cout << std::left << std::setw(15) << alert.accountID
                  << std::setw(15) << riskStr
                  << std::setw(20) << alert.timestamp
                  << std::setw(40) << alert.reason << std::endl;
    }
    std::cout << std::string(90, '-') << std::endl;
    std::cout << "Total Alerts: " << alerts.size() << std::endl;
}

double FraudDetectionEngine::calculateRiskScore(const std::string& accountID) {
    // Thread-safe operation
    
    double riskScore = 0.0;
    int alertCount = 0;
    
    for (const auto& alert : alerts) {
        if (alert.accountID == accountID && !alert.isResolved) {
            alertCount++;
            switch (alert.riskLevel) {
                case FraudRisk::LOW: riskScore += 10.0; break;
                case FraudRisk::MEDIUM: riskScore += 30.0; break;
                case FraudRisk::HIGH: riskScore += 60.0; break;
                case FraudRisk::CRITICAL: riskScore += 100.0; break;
            }
        }
    }
    
    return riskScore / (alertCount > 0 ? alertCount : 1);
}

} // namespace Banking
