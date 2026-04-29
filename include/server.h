#ifndef SERVER_H
#define SERVER_H

#include <string>
#include <map>
#include <functional>
#include "account.h"
#include "transaction.h"
#include "frauddetection.h"

namespace Banking {

class BankingServer {
private:
    AccountManager accountManager;
    TransactionManager transactionManager;
    FraudDetectionEngine fraudDetector;
    std::map<std::string, std::string> sessions;  // token -> accountID
    
public:
    BankingServer();
    
    // API Endpoints
    
    // Account Management
    std::string createAccount(const std::string& userName, const std::string& email,
                             const std::string& phone, const std::string& password,
                             const std::string& accountType);
    
    std::string login(const std::string& userName, const std::string& password);
    
    bool logout(const std::string& token);
    
    std::string getBalance(const std::string& token);
    
    std::string getAccountInfo(const std::string& token);
    
    // Transaction Operations
    std::string deposit(const std::string& token, double amount, 
                       const std::string& description = "");
    
    std::string withdraw(const std::string& token, double amount,
                        const std::string& description = "");
    
    std::string transfer(const std::string& token, const std::string& toAccountID,
                        double amount, const std::string& description = "");
    
    // Transaction History
    std::string getTransactionHistory(const std::string& token);
    
    // Fraud Detection
    std::string getFraudAlerts(const std::string& token);
    
    // Admin functions
    std::string getAllAccounts(const std::string& adminToken);
    std::string getAllTransactions(const std::string& adminToken);
    std::string getSystemStats(const std::string& adminToken);
    
    // Helper methods
    bool validateToken(const std::string& token);
    std::string getAccountIDFromToken(const std::string& token);
    
    // System
    void shutdown();
};

} // namespace Banking

#endif // SERVER_H
