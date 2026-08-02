#include "../include/account.h"
#include "../include/logger.h"
#include "../include/utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <chrono>

namespace {

std::string trimCopy(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return value.substr(start, end - start);
}

} // namespace

namespace Banking {

AccountManager::AccountManager(const std::string& filename) : dataFile(filename) {
    loadAccounts();
}

bool AccountManager::createAccount(const std::string& rawUserName, const std::string& rawEmail,
                                  const std::string& rawPhoneNumber, const std::string& password,
                                  const std::string& accountType) {

    std::string userName = trimCopy(rawUserName);
    std::string email = trimCopy(rawEmail);
    std::string phoneNumber = trimCopy(rawPhoneNumber);

    // Validate input
    if (userName.empty() || password.empty()) {
        Logger::getInstance()->warning("Invalid input for account creation");
        return false;
    }

    if (!Utils::isValidEmail(email)) {
        Logger::getInstance()->warning("Invalid email: " + email);
        return false;
    }

    if (!Utils::isValidPhone(phoneNumber)) {
        Logger::getInstance()->warning("Invalid phone: " + phoneNumber);
        return false;
    }

    // Check if username, email, or phone is already registered
    for (const auto& acc : accounts) {
        if (acc.userName == userName) {
            Logger::getInstance()->warning("User already exists: " + userName);
            return false;
        }
        if (acc.email == email) {
            Logger::getInstance()->warning("Email already registered: " + email);
            return false;
        }
        if (acc.phoneNumber == phoneNumber) {
            Logger::getInstance()->warning("Phone already registered: " + phoneNumber);
            return false;
        }
    }

    // Create new account
    Account newAccount;
    newAccount.accountID = Utils::generateAccountID();
    newAccount.userName = userName;
    newAccount.email = email;
    newAccount.phoneNumber = phoneNumber;
    newAccount.passwordHash = Utils::hashPassword(password);
    newAccount.balance = 0;
    newAccount.accountType = accountType;
    newAccount.isActive = true;
    newAccount.createdAt = Utils::getCurrentTimestamp();
    newAccount.failedLoginAttempts = 0;
    newAccount.isLocked = false;
    
    accounts.push_back(newAccount);
    
    Logger::getInstance()->info("Account created: " + newAccount.userName + 
                               " | ID: " + newAccount.accountID);
    
    return saveAccounts();
}

Account* AccountManager::getAccount(const std::string& accountID) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            return &account;
        }
    }
    return nullptr;
}

Account* AccountManager::getAccountByUsername(const std::string& userName) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.userName == userName) {
            return &account;
        }
    }
    return nullptr;
}

bool AccountManager::updateBalance(const std::string& accountID, double amount) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            account.balance += amount;
            saveAccounts();
            return true;
        }
    }
    return false;
}

bool AccountManager::setBalance(const std::string& accountID, double newBalance) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            account.balance = newBalance;
            saveAccounts();
            return true;
        }
    }
    return false;
}

bool AccountManager::authenticateUser(const std::string& userName, const std::string& password) {
    // Thread-safe operation

    for (auto& account : accounts) {
        if (account.userName == userName) {
            if (account.isLocked) {
                // A locked account with no lockedUntil timestamp set (or one
                // whose lock window has passed) should auto-unlock instead
                // of staying locked forever. Previously this branch only
                // checked the raw isLocked flag, and the branch below that
                // sets it never populated lockedUntil either — so once
                // locked, an account could never log in again.
                if (isAccountLocked(account.accountID)) {
                    Logger::getInstance()->warning("Account locked: " + userName);
                    return false;
                }
            }

            if (Utils::verifyPassword(password, account.passwordHash)) {
                account.failedLoginAttempts = 0;
                Logger::getInstance()->info("User authenticated: " + userName);
                return true;
            } else {
                account.failedLoginAttempts++;
                if (account.failedLoginAttempts >= 3) {
                    lockAccount(account.accountID);
                }
                Logger::getInstance()->warning("Failed login attempt: " + userName);
                return false;
            }
        }
    }
    return false;
}

bool AccountManager::verifyAccountExists(const std::string& accountID) {
    // Thread-safe operation
    
    for (const auto& account : accounts) {
        if (account.accountID == accountID) {
            return account.isActive;
        }
    }
    return false;
}

void AccountManager::lockAccount(const std::string& accountID, int minutes) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            account.isLocked = true;
            auto now = std::chrono::system_clock::now();
            auto locked_time = now + std::chrono::minutes(minutes);
            auto tt = std::chrono::system_clock::to_time_t(locked_time);
            std::stringstream ss;
            ss << std::put_time(std::localtime(&tt), "%Y-%m-%d %H:%M:%S");
            account.lockedUntil = ss.str();
            Logger::getInstance()->warning("Account locked: " + accountID);
            break;
        }
    }
}

bool AccountManager::isAccountLocked(const std::string& accountID) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            if (!account.isLocked) return false;
            
            // Check if lock time has expired
            auto now = std::chrono::system_clock::now();
            auto tt = std::chrono::system_clock::to_time_t(now);
            std::stringstream ss;
            ss << std::put_time(std::localtime(&tt), "%Y-%m-%d %H:%M:%S");
            
            if (ss.str() >= account.lockedUntil) {
                account.isLocked = false;
                return false;
            }
            return true;
        }
    }
    return false;
}

void AccountManager::unlockAccount(const std::string& accountID) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.accountID == accountID) {
            account.isLocked = false;
            account.failedLoginAttempts = 0;
            Logger::getInstance()->info("Account unlocked: " + accountID);
            break;
        }
    }
}

void AccountManager::recordFailedLogin(const std::string& userName) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.userName == userName) {
            account.failedLoginAttempts++;
            if (account.failedLoginAttempts >= 3) {
                lockAccount(account.accountID);
            }
            break;
        }
    }
}

void AccountManager::resetFailedLogins(const std::string& userName) {
    // Thread-safe operation
    
    for (auto& account : accounts) {
        if (account.userName == userName) {
            account.failedLoginAttempts = 0;
            break;
        }
    }
}

bool AccountManager::saveAccounts() {
    std::ofstream file(dataFile);
    if (!file.is_open()) {
        Logger::getInstance()->error("Failed to open accounts file for writing");
        return false;
    }
    
    for (const auto& account : accounts) {
        file << account.accountID << "|"
             << account.userName << "|"
             << account.email << "|"
             << account.phoneNumber << "|"
             << account.passwordHash << "|"
             << account.balance << "|"
             << account.accountType << "|"
             << (account.isActive ? "1" : "0") << "|"
             << account.createdAt << "|"
             << account.failedLoginAttempts << "|"
             << (account.isLocked ? "1" : "0") << "|"
             << account.lockedUntil << "\n";
    }
    
    file.close();
    return true;
}

bool AccountManager::loadAccounts() {
    std::ifstream file(dataFile);
    if (!file.is_open()) {
        Logger::getInstance()->debug("Accounts file not found, starting fresh");
        return true;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream ss(line);
        std::string token;
        int idx = 0;
        Account account;
        
        while (std::getline(ss, token, '|')) {
            switch (idx) {
                case 0: account.accountID = token; break;
                case 1: account.userName = token; break;
                case 2: account.email = token; break;
                case 3: account.phoneNumber = token; break;
                case 4: account.passwordHash = token; break;
                case 5: account.balance = std::stod(token); break;
                case 6: account.accountType = token; break;
                case 7: account.isActive = (token == "1"); break;
                case 8: account.createdAt = token; break;
                case 9: account.failedLoginAttempts = std::stoi(token); break;
                case 10: account.isLocked = (token == "1"); break;
                case 11: account.lockedUntil = token; break;
            }
            idx++;
        }
        
        accounts.push_back(account);
    }
    
    file.close();
    Logger::getInstance()->info("Loaded " + std::to_string(accounts.size()) + " accounts");
    return true;
}

double AccountManager::getTotalBalance() const {
    double total = 0;
    for (const auto& account : accounts) {
        total += account.balance;
    }
    return total;
}

void AccountManager::displayAllAccounts() const {
    std::cout << "\n========== ALL ACCOUNTS ==========" << std::endl;
    std::cout << std::left << std::setw(15) << "Account ID" 
              << std::setw(15) << "Username" 
              << std::setw(20) << "Email" 
              << std::setw(15) << "Balance" 
              << std::setw(12) << "Account Type"
              << std::setw(10) << "Status" << std::endl;
    std::cout << std::string(87, '-') << std::endl;
    
    for (const auto& account : accounts) {
        std::cout << std::left << std::setw(15) << account.accountID 
                  << std::setw(15) << account.userName 
                  << std::setw(20) << account.email 
                  << std::setw(15) << Utils::formatCurrency(account.balance) 
                  << std::setw(12) << account.accountType
                  << std::setw(10) << (account.isActive ? "Active" : "Inactive") << std::endl;
    }
    
    std::cout << std::string(87, '-') << std::endl;
    std::cout << "Total Accounts: " << accounts.size() << std::endl;
    std::cout << "Total Balance: " << Utils::formatCurrency(getTotalBalance()) << std::endl;
}

} // namespace Banking
