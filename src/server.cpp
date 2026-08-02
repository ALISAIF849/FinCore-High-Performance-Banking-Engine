#include "../include/server.h"
#include "../include/logger.h"
#include "../include/utils.h"
#include <sstream>
#include <iomanip>

namespace {

std::string jsonEscape(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char ch : value) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += ch;
        }
    }
    return out;
}

} // namespace

namespace Banking {

BankingServer::BankingServer() {
    Logger::getInstance()->info("Banking Server initialized");
}

std::string BankingServer::createAccount(const std::string& userName, const std::string& email,
                                        const std::string& phone, const std::string& password,
                                        const std::string& accountType) {
    if (!Utils::isValidEmail(email) || !Utils::isValidPhone(phone)) {
        return "{\"status\": \"error\", \"message\": \"Invalid email or phone format\"}";
    }
    
    if (accountManager.createAccount(userName, email, phone, password, accountType)) {
        Account* acc = accountManager.getAccountByUsername(userName);
        if (acc) {
            std::stringstream ss;
            ss << "{\"status\": \"success\", \"accountID\": \"" << acc->accountID 
               << "\", \"message\": \"Account created successfully\"}";
            return ss.str();
        }
    }
    
    return "{\"status\": \"error\", \"message\": \"Failed to create account\"}";
}

std::string BankingServer::login(const std::string& userName, const std::string& password) {
    if (accountManager.authenticateUser(userName, password)) {
        Account* acc = accountManager.getAccountByUsername(userName);
        if (acc) {
            std::string token = Utils::generateToken(acc->accountID);
            sessions[token] = acc->accountID;
            
            std::stringstream ss;
            ss << "{\"status\": \"success\", \"token\": \"" << token 
               << "\", \"accountID\": \"" << acc->accountID 
               << "\", \"message\": \"Login successful\"}";
            return ss.str();
        }
    }
    
    return "{\"status\": \"error\", \"message\": \"Invalid credentials\"}";
}

bool BankingServer::logout(const std::string& token) {
    auto it = sessions.find(token);
    if (it != sessions.end()) {
        sessions.erase(it);
        Logger::getInstance()->info("User logged out: " + token);
        return true;
    }
    return false;
}

std::string BankingServer::getBalance(const std::string& token) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    Account* acc = accountManager.getAccount(accountID);
    
    if (acc) {
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "{\"status\": \"success\", \"accountID\": \"" << acc->accountID 
           << "\", \"balance\": " << acc->balance 
           << ", \"currency\": \"INR\"}";
        return ss.str();
    }
    
    return "{\"status\": \"error\", \"message\": \"Account not found\"}";
}

std::string BankingServer::getAccountInfo(const std::string& token) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    Account* acc = accountManager.getAccount(accountID);
    
    if (acc) {
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "{\"status\": \"success\", \"accountID\": \"" << acc->accountID
           << "\", \"userName\": \"" << jsonEscape(acc->userName)
           << "\", \"email\": \"" << jsonEscape(acc->email)
           << "\", \"phone\": \"" << jsonEscape(acc->phoneNumber)
           << "\", \"balance\": " << acc->balance
           << ", \"accountType\": \"" << jsonEscape(acc->accountType)
           << "\", \"isActive\": " << (acc->isActive ? "true" : "false")
           << ", \"createdAt\": \"" << acc->createdAt << "\"}";
        return ss.str();
    }
    
    return "{\"status\": \"error\", \"message\": \"Account not found\"}";
}

std::string BankingServer::deposit(const std::string& token, double amount, 
                                  const std::string& description) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    if (amount <= 0) {
        return "{\"status\": \"error\", \"message\": \"Invalid amount\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    Account* acc = accountManager.getAccount(accountID);
    
    if (!acc) {
        return "{\"status\": \"error\", \"message\": \"Account not found\"}";
    }
    
    double balanceBefore = acc->balance;

    if (transactionManager.deposit(accountID, amount, description, balanceBefore, balanceBefore + amount)) {
        accountManager.updateBalance(accountID, amount);
        
        // Check for fraud
        FraudRisk risk = fraudDetector.analyzeTransaction(accountID, amount, "DEPOSIT");
        
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "{\"status\": \"success\", \"message\": \"Deposit successful\", "
           << "\"amount\": " << amount 
           << ", \"balanceBefore\": " << balanceBefore 
           << ", \"balanceAfter\": " << (balanceBefore + amount) << "}";
        
        return ss.str();
    }
    
    return "{\"status\": \"error\", \"message\": \"Deposit failed\"}";
}

std::string BankingServer::withdraw(const std::string& token, double amount,
                                   const std::string& description) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    if (amount <= 0) {
        return "{\"status\": \"error\", \"message\": \"Invalid amount\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    Account* acc = accountManager.getAccount(accountID);
    
    if (!acc) {
        return "{\"status\": \"error\", \"message\": \"Account not found\"}";
    }
    
    if (acc->balance < amount) {
        Logger::getInstance()->warning("Insufficient balance: " + accountID);
        return "{\"status\": \"error\", \"message\": \"Insufficient balance\"}";
    }
    
    double balanceBefore = acc->balance;

    if (transactionManager.withdraw(accountID, amount, description, balanceBefore, balanceBefore - amount)) {
        accountManager.updateBalance(accountID, -amount);
        
        // Check for fraud
        FraudRisk risk = fraudDetector.analyzeTransaction(accountID, amount, "WITHDRAWAL");
        
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "{\"status\": \"success\", \"message\": \"Withdrawal successful\", "
           << "\"amount\": " << amount 
           << ", \"balanceBefore\": " << balanceBefore 
           << ", \"balanceAfter\": " << (balanceBefore - amount) << "}";
        
        return ss.str();
    }
    
    return "{\"status\": \"error\", \"message\": \"Withdrawal failed\"}";
}

std::string BankingServer::transfer(const std::string& token, const std::string& toAccountID,
                                   double amount, const std::string& description) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    if (amount <= 0) {
        return "{\"status\": \"error\", \"message\": \"Invalid amount\"}";
    }
    
    std::string fromAccountID = getAccountIDFromToken(token);
    Account* fromAcc = accountManager.getAccount(fromAccountID);
    Account* toAcc = accountManager.getAccount(toAccountID);
    
    if (!fromAcc || !toAcc) {
        return "{\"status\": \"error\", \"message\": \"Account not found\"}";
    }
    
    if (fromAcc->balance < amount) {
        return "{\"status\": \"error\", \"message\": \"Insufficient balance\"}";
    }
    
    double fromBalanceBefore = fromAcc->balance;
    double toBalanceBefore = toAcc->balance;
    
    if (transactionManager.transfer(fromAccountID, toAccountID, amount, description,
                                   fromBalanceBefore, fromBalanceBefore - amount)) {
        accountManager.updateBalance(fromAccountID, -amount);
        accountManager.updateBalance(toAccountID, amount);
        
        // Check for fraud
        FraudRisk risk = fraudDetector.analyzeTransaction(fromAccountID, amount, "TRANSFER");
        
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "{\"status\": \"success\", \"message\": \"Transfer successful\", "
           << "\"amount\": " << amount 
           << ", \"fromBalance\": " << (fromBalanceBefore - amount) 
           << ", \"toBalance\": " << (toBalanceBefore + amount) << "}";
        
        return ss.str();
    }
    
    return "{\"status\": \"error\", \"message\": \"Transfer failed\"}";
}

std::string BankingServer::getTransactionHistory(const std::string& token) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    auto transactions = transactionManager.getAccountTransactions(accountID);
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{\"status\": \"success\", \"transactions\": [";
    
    for (size_t i = 0; i < transactions.size(); ++i) {
        const auto& txn = transactions[i];
        std::string typeStr;
        
        switch (txn.type) {
            case TransactionType::DEPOSIT: typeStr = "DEPOSIT"; break;
            case TransactionType::WITHDRAWAL: typeStr = "WITHDRAWAL"; break;
            case TransactionType::TRANSFER: typeStr = "TRANSFER"; break;
            case TransactionType::TRANSFER_RECEIVED: typeStr = "TRANSFER_RECEIVED"; break;
        }

        // A TRANSFER record is stored once, from the sender's side. From the
        // recipient's own statement, the same record reads as money in, not out.
        if (txn.type == TransactionType::TRANSFER && txn.toAccount == accountID) {
            typeStr = "TRANSFER_RECEIVED";
        }

        ss << "{\"transactionID\": \"" << txn.transactionID
           << "\", \"type\": \"" << typeStr
           << "\", \"amount\": " << txn.amount
           << ", \"balanceAfter\": " << txn.balanceAfter
           << ", \"timestamp\": \"" << txn.timestamp
           << "\", \"description\": \"" << jsonEscape(txn.description) << "\"}";
        
        if (i < transactions.size() - 1) ss << ",";
    }
    
    ss << "]}";
    return ss.str();
}

std::string BankingServer::getFraudAlerts(const std::string& token) {
    if (!validateToken(token)) {
        return "{\"status\": \"error\", \"message\": \"Invalid or expired token\"}";
    }
    
    std::string accountID = getAccountIDFromToken(token);
    auto alerts = fraudDetector.getAlerts(accountID);
    
    std::stringstream ss;
    ss << "{\"status\": \"success\", \"alerts\": [";
    
    for (size_t i = 0; i < alerts.size(); ++i) {
        const auto& alert = alerts[i];
        std::string riskStr;
        
        switch (alert.riskLevel) {
            case FraudRisk::LOW: riskStr = "LOW"; break;
            case FraudRisk::MEDIUM: riskStr = "MEDIUM"; break;
            case FraudRisk::HIGH: riskStr = "HIGH"; break;
            case FraudRisk::CRITICAL: riskStr = "CRITICAL"; break;
        }
        
        ss << "{\"reason\": \"" << alert.reason 
           << "\", \"riskLevel\": \"" << riskStr 
           << "\", \"timestamp\": \"" << alert.timestamp 
           << "\", \"isResolved\": " << (alert.isResolved ? "true" : "false") << "}";
        
        if (i < alerts.size() - 1) ss << ",";
    }
    
    ss << "]}";
    return ss.str();
}

std::string BankingServer::getAllAccounts(const std::string& adminToken) {
    // Simple admin check
    if (adminToken != "ADMIN_TOKEN") {
        return "{\"status\": \"error\", \"message\": \"Unauthorized\"}";
    }
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{\"status\": \"success\", \"totalAccounts\": " << accountManager.getTotalAccounts() 
       << ", \"totalBalance\": " << accountManager.getTotalBalance() << "}";
    
    return ss.str();
}

std::string BankingServer::getAllTransactions(const std::string& adminToken) {
    if (adminToken != "ADMIN_TOKEN") {
        return "{\"status\": \"error\", \"message\": \"Unauthorized\"}";
    }
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{\"status\": \"success\", \"totalTransactions\": " << transactionManager.getTotalTransactions() 
       << ", \"totalDeposits\": " << transactionManager.getTotalDeposits() 
       << ", \"totalWithdrawals\": " << transactionManager.getTotalWithdrawals() 
       << ", \"totalTransfers\": " << transactionManager.getTotalTransfers() << "}";
    
    return ss.str();
}

std::string BankingServer::getSystemStats(const std::string& adminToken) {
    if (adminToken != "ADMIN_TOKEN") {
        return "{\"status\": \"error\", \"message\": \"Unauthorized\"}";
    }
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{\"status\": \"success\", "
       << "\"totalAccounts\": " << accountManager.getTotalAccounts() << ", "
       << "\"totalBalance\": " << accountManager.getTotalBalance() << ", "
       << "\"totalTransactions\": " << transactionManager.getTotalTransactions() << ", "
       << "\"activeSessions\": " << sessions.size() << "}";
    
    return ss.str();
}

bool BankingServer::validateToken(const std::string& token) {
    return sessions.find(token) != sessions.end();
}

std::string BankingServer::getAccountIDFromToken(const std::string& token) {
    auto it = sessions.find(token);
    if (it != sessions.end()) {
        return it->second;
    }
    return "";
}

void BankingServer::shutdown() {
    Logger::getInstance()->info("Banking Server shutting down");
    sessions.clear();
}

} // namespace Banking
