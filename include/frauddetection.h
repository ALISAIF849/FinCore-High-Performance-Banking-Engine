#ifndef FRAUDDETECTION_H
#define FRAUDDETECTION_H

#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <iomanip>
#include "transaction.h"

namespace Banking {

enum class FraudRisk {
    LOW,
    MEDIUM,
    HIGH,
    CRITICAL
};

struct FraudAlert {
    std::string accountID;
    std::string reason;
    FraudRisk riskLevel;
    std::string timestamp;
    bool isResolved;
};

class FraudDetectionEngine {
private:
    std::vector<FraudAlert> alerts;
    
    // Thresholds
    static const double LARGE_TRANSACTION_THRESHOLD;
    static const int RAPID_TRANSACTION_LIMIT;
    static const int RAPID_TRANSACTION_WINDOW;
    
public:
    FraudDetectionEngine();
    
    // Fraud detection methods
    FraudRisk analyzeTransaction(const std::string& accountID, double amount,
                                const std::string& txnType);
    
    FraudRisk checkLargeTransaction(const std::string& accountID, double amount);
    FraudRisk checkRapidTransactions(const std::string& accountID, 
                                    const std::vector<Transaction>& recentTransactions);
    FraudRisk checkUnusualPattern(const std::string& accountID, double amount);
    FraudRisk checkGeographicAnomaly(const std::string& accountID, 
                                    const std::string& location);
    
    // Alert management
    void createAlert(const std::string& accountID, const std::string& reason,
                    FraudRisk riskLevel);
    std::vector<FraudAlert> getAlerts(const std::string& accountID);
    std::vector<FraudAlert> getUnresolvedAlerts();
    
    void resolveAlert(const std::string& accountID, const std::string& reason);
    void displayAlerts() const;
    
    // Risk scoring
    double calculateRiskScore(const std::string& accountID);
};

} // namespace Banking

#endif // FRAUDDETECTION_H
