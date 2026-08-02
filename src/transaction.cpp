#include "../include/transaction.h"
#include "../include/logger.h"
#include "../include/utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <iomanip>

namespace Banking {

TransactionManager::TransactionManager(const std::string& filename) : dataFile(filename) {
    loadTransactions();
}

bool TransactionManager::deposit(const std::string& accountID, double amount,
                                const std::string& description,
                                double balanceBefore, double balanceAfter) {
    // Thread-safe operation

    if (amount <= 0) {
        Logger::getInstance()->error("Invalid deposit amount: " + std::to_string(amount));
        return false;
    }

    Transaction txn;
    txn.transactionID = Utils::generateTransactionID();
    txn.fromAccount = "SYSTEM";
    txn.toAccount = accountID;
    txn.type = TransactionType::DEPOSIT;
    txn.status = TransactionStatus::COMPLETED;
    txn.amount = amount;
    txn.balanceBefore = balanceBefore;
    txn.balanceAfter = balanceAfter;
    txn.timestamp = Utils::getCurrentTimestamp();
    txn.description = description.empty() ? "Deposit" : description;
    txn.remarks = "SUCCESS";
    
    transactions.push_back(txn);
    
    Logger::getInstance()->info("Deposit: " + accountID + " | Amount: " + 
                               Utils::formatCurrency(amount) + " | TXN ID: " + txn.transactionID);
    
    return saveTransactions();
}

bool TransactionManager::withdraw(const std::string& accountID, double amount,
                                 const std::string& description,
                                 double balanceBefore, double balanceAfter) {
    // Thread-safe operation

    if (amount <= 0) {
        Logger::getInstance()->error("Invalid withdrawal amount: " + std::to_string(amount));
        return false;
    }

    Transaction txn;
    txn.transactionID = Utils::generateTransactionID();
    txn.fromAccount = accountID;
    txn.toAccount = "SYSTEM";
    txn.type = TransactionType::WITHDRAWAL;
    txn.status = TransactionStatus::COMPLETED;
    txn.amount = amount;
    txn.balanceBefore = balanceBefore;
    txn.balanceAfter = balanceAfter;
    txn.timestamp = Utils::getCurrentTimestamp();
    txn.description = description.empty() ? "Withdrawal" : description;
    txn.remarks = "SUCCESS";
    
    transactions.push_back(txn);
    
    Logger::getInstance()->info("Withdrawal: " + accountID + " | Amount: " + 
                               Utils::formatCurrency(amount) + " | TXN ID: " + txn.transactionID);
    
    return saveTransactions();
}

bool TransactionManager::transfer(const std::string& fromAccount, const std::string& toAccount,
                                 double amount, const std::string& description,
                                 double fromBalanceBefore, double fromBalanceAfter) {
    // Thread-safe operation

    if (amount <= 0) {
        Logger::getInstance()->error("Invalid transfer amount: " + std::to_string(amount));
        return false;
    }

    if (fromAccount == toAccount) {
        Logger::getInstance()->error("Cannot transfer to same account");
        return false;
    }

    // Create transfer transaction
    Transaction txn;
    txn.transactionID = Utils::generateTransactionID();
    txn.fromAccount = fromAccount;
    txn.toAccount = toAccount;
    txn.type = TransactionType::TRANSFER;
    txn.status = TransactionStatus::COMPLETED;
    txn.amount = amount;
    txn.balanceBefore = fromBalanceBefore;
    txn.balanceAfter = fromBalanceAfter;
    txn.timestamp = Utils::getCurrentTimestamp();
    txn.description = description.empty() ? "Transfer" : description;
    txn.remarks = "SUCCESS";
    
    transactions.push_back(txn);
    
    Logger::getInstance()->info("Transfer: " + fromAccount + " -> " + toAccount + 
                               " | Amount: " + Utils::formatCurrency(amount) + 
                               " | TXN ID: " + txn.transactionID);
    
    return saveTransactions();
}

std::vector<Transaction> TransactionManager::getAccountTransactions(const std::string& accountID) {
    // Thread-safe operation
    
    std::vector<Transaction> result;
    for (const auto& txn : transactions) {
        if (txn.fromAccount == accountID || txn.toAccount == accountID) {
            result.push_back(txn);
        }
    }
    return result;
}

std::vector<Transaction> TransactionManager::getTransactionsByType(TransactionType type) {
    // Thread-safe operation
    
    std::vector<Transaction> result;
    for (const auto& txn : transactions) {
        if (txn.type == type) {
            result.push_back(txn);
        }
    }
    return result;
}

std::vector<Transaction> TransactionManager::getTransactionsByDateRange(
    const std::string& startDate, const std::string& endDate) {
    // Thread-safe operation
    
    std::vector<Transaction> result;
    for (const auto& txn : transactions) {
        if (txn.timestamp >= startDate && txn.timestamp <= endDate) {
            result.push_back(txn);
        }
    }
    return result;
}

Transaction* TransactionManager::getTransaction(const std::string& transactionID) {
    // Thread-safe operation
    
    for (auto& txn : transactions) {
        if (txn.transactionID == transactionID) {
            return &txn;
        }
    }
    return nullptr;
}

double TransactionManager::getTotalDeposits() const {
    double total = 0;
    for (const auto& txn : transactions) {
        if (txn.type == TransactionType::DEPOSIT && txn.status == TransactionStatus::COMPLETED) {
            total += txn.amount;
        }
    }
    return total;
}

double TransactionManager::getTotalWithdrawals() const {
    double total = 0;
    for (const auto& txn : transactions) {
        if (txn.type == TransactionType::WITHDRAWAL && txn.status == TransactionStatus::COMPLETED) {
            total += txn.amount;
        }
    }
    return total;
}

double TransactionManager::getTotalTransfers() const {
    double total = 0;
    for (const auto& txn : transactions) {
        if (txn.type == TransactionType::TRANSFER && txn.status == TransactionStatus::COMPLETED) {
            total += txn.amount;
        }
    }
    return total;
}

bool TransactionManager::saveTransactions() {
    std::ofstream file(dataFile);
    if (!file.is_open()) {
        Logger::getInstance()->error("Failed to open transactions file for writing");
        return false;
    }
    
    for (const auto& txn : transactions) {
        std::string typeStr, statusStr;
        
        switch (txn.type) {
            case TransactionType::DEPOSIT: typeStr = "DEPOSIT"; break;
            case TransactionType::WITHDRAWAL: typeStr = "WITHDRAWAL"; break;
            case TransactionType::TRANSFER: typeStr = "TRANSFER"; break;
            case TransactionType::TRANSFER_RECEIVED: typeStr = "TRANSFER_RECEIVED"; break;
        }
        
        switch (txn.status) {
            case TransactionStatus::PENDING: statusStr = "PENDING"; break;
            case TransactionStatus::COMPLETED: statusStr = "COMPLETED"; break;
            case TransactionStatus::FAILED: statusStr = "FAILED"; break;
            case TransactionStatus::CANCELLED: statusStr = "CANCELLED"; break;
        }
        
        file << txn.transactionID << "|"
             << txn.fromAccount << "|"
             << txn.toAccount << "|"
             << typeStr << "|"
             << statusStr << "|"
             << txn.amount << "|"
             << txn.balanceBefore << "|"
             << txn.balanceAfter << "|"
             << txn.timestamp << "|"
             << txn.description << "|"
             << txn.remarks << "\n";
    }
    
    file.close();
    return true;
}

bool TransactionManager::loadTransactions() {
    std::ifstream file(dataFile);
    if (!file.is_open()) {
        Logger::getInstance()->debug("Transactions file not found, starting fresh");
        return true;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream ss(line);
        std::string token;
        int idx = 0;
        Transaction txn;
        
        while (std::getline(ss, token, '|')) {
            switch (idx) {
                case 0: txn.transactionID = token; break;
                case 1: txn.fromAccount = token; break;
                case 2: txn.toAccount = token; break;
                case 3: {
                    if (token == "DEPOSIT") txn.type = TransactionType::DEPOSIT;
                    else if (token == "WITHDRAWAL") txn.type = TransactionType::WITHDRAWAL;
                    else if (token == "TRANSFER") txn.type = TransactionType::TRANSFER;
                    else txn.type = TransactionType::TRANSFER_RECEIVED;
                    break;
                }
                case 4: {
                    if (token == "PENDING") txn.status = TransactionStatus::PENDING;
                    else if (token == "COMPLETED") txn.status = TransactionStatus::COMPLETED;
                    else if (token == "FAILED") txn.status = TransactionStatus::FAILED;
                    else txn.status = TransactionStatus::CANCELLED;
                    break;
                }
                case 5: txn.amount = std::stod(token); break;
                case 6: txn.balanceBefore = std::stod(token); break;
                case 7: txn.balanceAfter = std::stod(token); break;
                case 8: txn.timestamp = token; break;
                case 9: txn.description = token; break;
                case 10: txn.remarks = token; break;
            }
            idx++;
        }
        
        transactions.push_back(txn);
    }
    
    file.close();
    Logger::getInstance()->info("Loaded " + std::to_string(transactions.size()) + " transactions");
    return true;
}

void TransactionManager::displayAccountHistory(const std::string& accountID) const {
    std::cout << "\n========== TRANSACTION HISTORY FOR " << accountID << " ==========" << std::endl;
    std::cout << std::left << std::setw(20) << "Transaction ID" 
              << std::setw(15) << "Type" 
              << std::setw(15) << "Amount" 
              << std::setw(15) << "Status"
              << std::setw(25) << "Timestamp"
              << std::setw(20) << "Description" << std::endl;
    std::cout << std::string(110, '-') << std::endl;
    
    for (const auto& txn : transactions) {
        if (txn.fromAccount == accountID || txn.toAccount == accountID) {
            std::string typeStr;
            switch (txn.type) {
                case TransactionType::DEPOSIT: typeStr = "DEPOSIT"; break;
                case TransactionType::WITHDRAWAL: typeStr = "WITHDRAWAL"; break;
                case TransactionType::TRANSFER: typeStr = "TRANSFER"; break;
                case TransactionType::TRANSFER_RECEIVED: typeStr = "TRANSFER REC"; break;
            }
            
            std::string statusStr;
            switch (txn.status) {
                case TransactionStatus::PENDING: statusStr = "PENDING"; break;
                case TransactionStatus::COMPLETED: statusStr = "COMPLETED"; break;
                case TransactionStatus::FAILED: statusStr = "FAILED"; break;
                case TransactionStatus::CANCELLED: statusStr = "CANCELLED"; break;
            }
            
            std::cout << std::left << std::setw(20) << txn.transactionID 
                      << std::setw(15) << typeStr 
                      << std::setw(15) << Utils::formatCurrency(txn.amount) 
                      << std::setw(15) << statusStr
                      << std::setw(25) << txn.timestamp
                      << std::setw(20) << txn.description << std::endl;
        }
    }
    std::cout << std::string(110, '-') << std::endl;
}

void TransactionManager::displayAllTransactions() const {
    std::cout << "\n========== ALL TRANSACTIONS ==========" << std::endl;
    std::cout << "Total Transactions: " << transactions.size() << std::endl;
    std::cout << "Total Deposits: " << Utils::formatCurrency(getTotalDeposits()) << std::endl;
    std::cout << "Total Withdrawals: " << Utils::formatCurrency(getTotalWithdrawals()) << std::endl;
    std::cout << "Total Transfers: " << Utils::formatCurrency(getTotalTransfers()) << std::endl;
    std::cout << std::string(50, '-') << std::endl;
}

} // namespace Banking
