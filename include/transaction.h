#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <string>
#include <vector>
#include <ctime>
#include <iostream>
#include <iomanip>

namespace Banking {

enum class TransactionType {
    DEPOSIT,
    WITHDRAWAL,
    TRANSFER,
    TRANSFER_RECEIVED
};

enum class TransactionStatus {
    PENDING,
    COMPLETED,
    FAILED,
    CANCELLED
};

struct Transaction {
    std::string transactionID;
    std::string fromAccount;
    std::string toAccount;
    TransactionType type;
    TransactionStatus status;
    double amount;
    double balanceBefore;
    double balanceAfter;
    std::string timestamp;
    std::string description;
    std::string remarks;  // For fraud flags, etc
    
    Transaction() : type(TransactionType::DEPOSIT), status(TransactionStatus::PENDING),
                   amount(0), balanceBefore(0), balanceAfter(0) {}
};

class TransactionManager {
private:
    std::vector<Transaction> transactions;
    std::string dataFile;

public:
    TransactionManager(const std::string& filename = "database/transactions.dat");
    
    // Transaction operations
    bool deposit(const std::string& accountID, double amount,
                const std::string& description = "Deposit",
                double balanceBefore = 0, double balanceAfter = 0);

    bool withdraw(const std::string& accountID, double amount,
                 const std::string& description = "Withdrawal",
                 double balanceBefore = 0, double balanceAfter = 0);

    bool transfer(const std::string& fromAccount, const std::string& toAccount,
                 double amount, const std::string& description = "Transfer",
                 double fromBalanceBefore = 0, double fromBalanceAfter = 0);
    
    // Query operations
    std::vector<Transaction> getAccountTransactions(const std::string& accountID);
    std::vector<Transaction> getTransactionsByType(TransactionType type);
    std::vector<Transaction> getTransactionsByDateRange(
        const std::string& startDate, const std::string& endDate);
    
    Transaction* getTransaction(const std::string& transactionID);
    
    // Statistics
    int getTotalTransactions() const { return transactions.size(); }
    double getTotalDeposits() const;
    double getTotalWithdrawals() const;
    double getTotalTransfers() const;
    
    // Persistence
    bool saveTransactions();
    bool loadTransactions();
    
    // Display
    void displayAccountHistory(const std::string& accountID) const;
    void displayAllTransactions() const;
};

} // namespace Banking

#endif // TRANSACTION_H
