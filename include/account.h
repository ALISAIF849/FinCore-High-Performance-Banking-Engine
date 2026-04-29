#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <string>
#include <vector>
#include <ctime>
#include <iostream>
#include <iomanip>
#include <sstream>

namespace Banking {

struct Account {
    std::string accountID;
    std::string userName;
    std::string email;
    std::string phoneNumber;
    std::string passwordHash;
    double balance;
    std::string accountType;
    bool isActive;
    std::string createdAt;
    int failedLoginAttempts;
    bool isLocked;
    std::string lockedUntil;
    
    Account() : balance(0), isActive(true), failedLoginAttempts(0), isLocked(false) {}
};

class AccountManager {
private:
    std::vector<Account> accounts;
    std::string dataFile;

public:
    AccountManager(const std::string& filename = "database/accounts.dat");
    
    // Account operations
    bool createAccount(const std::string& userName, const std::string& email,
                     const std::string& phoneNumber, const std::string& password,
                     const std::string& accountType = "savings");
    
    Account* getAccount(const std::string& accountID);
    Account* getAccountByUsername(const std::string& userName);
    
    bool updateBalance(const std::string& accountID, double amount);
    bool setBalance(const std::string& accountID, double newBalance);
    
    // Authentication
    bool authenticateUser(const std::string& userName, const std::string& password);
    bool verifyAccountExists(const std::string& accountID);
    
    // Account locking
    void lockAccount(const std::string& accountID, int minutes = 15);
    bool isAccountLocked(const std::string& accountID);
    void unlockAccount(const std::string& accountID);
    
    // Failed login tracking
    void recordFailedLogin(const std::string& userName);
    void resetFailedLogins(const std::string& userName);
    
    // Persistence
    bool saveAccounts();
    bool loadAccounts();
    
    // Utility
    int getTotalAccounts() const { return accounts.size(); }
    double getTotalBalance() const;
    
    void displayAllAccounts() const;
};

} // namespace Banking

#endif // ACCOUNT_H
