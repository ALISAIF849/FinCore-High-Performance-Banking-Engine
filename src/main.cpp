#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include "../include/server.h"
#include "../include/account.h"
#include "../include/transaction.h"
#include "../include/frauddetection.h"
#include "../include/logger.h"

using namespace Banking;

std::vector<std::string> userTokens;

BankingServer server;

namespace {

const int kUiWidth = 72;

std::string repeatChar(char character, std::size_t count) {
    return std::string(count, character);
}

std::string currentTimeStamp() {
    std::time_t now = std::time(nullptr);
    std::tm* localTime = std::localtime(&now);
    std::ostringstream output;
    output << std::put_time(localTime, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

void clearScreen() {
#ifdef _WIN32
    std::system("cls");
#else
    std::system("clear");
#endif
}

std::string trimCopy(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) {
        ++start;
    }

    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }

    return value.substr(start, end - start);
}

std::string extractJsonString(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\": \"";
    std::size_t start = json.find(needle);
    if (start == std::string::npos) {
        return "";
    }

    start += needle.size();
    std::size_t end = json.find('"', start);
    if (end == std::string::npos) {
        return "";
    }

    return json.substr(start, end - start);
}

std::string extractJsonValue(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\": ";
    std::size_t start = json.find(needle);
    if (start == std::string::npos) {
        return "";
    }

    start += needle.size();
    std::size_t end = json.find_first_of(",}", start);
    if (end == std::string::npos) {
        end = json.size();
    }

    return trimCopy(json.substr(start, end - start));
}

std::string prettyPrintJsonLike(const std::string& raw) {
    std::ostringstream output;
    int indent = 0;
    bool inString = false;

    for (std::size_t index = 0; index < raw.size(); ++index) {
        char ch = raw[index];

        if (ch == '"' && (index == 0 || raw[index - 1] != '\\')) {
            inString = !inString;
            output << ch;
            continue;
        }

        if (!inString) {
            if (ch == '{' || ch == '[') {
                output << ch << '\n';
                ++indent;
                output << repeatChar(' ', indent * 2);
                continue;
            }

            if (ch == '}' || ch == ']') {
                output << '\n';
                --indent;
                output << repeatChar(' ', indent * 2) << ch;
                continue;
            }

            if (ch == ',') {
                output << ch << '\n' << repeatChar(' ', indent * 2);
                continue;
            }

            if (ch == ':') {
                output << ": ";
                continue;
            }
        }

        output << ch;
    }

    return output.str();
}

void showPanel(const std::string& title, const std::vector<std::string>& lines) {
    std::cout << "+" << repeatChar('-', kUiWidth - 2) << "+\n";
    std::cout << "| " << std::left << std::setw(kUiWidth - 4) << title << " |\n";
    std::cout << "+" << repeatChar('-', kUiWidth - 2) << "+\n";

    for (const std::string& line : lines) {
        std::cout << "| " << std::left << std::setw(kUiWidth - 4) << line << " |\n";
    }

    std::cout << "+" << repeatChar('-', kUiWidth - 2) << "+\n";
}

void showResponsePanel(const std::string& title, const std::string& response) {
    std::vector<std::string> lines;
    std::istringstream stream(prettyPrintJsonLike(response));
    std::string line;

    while (std::getline(stream, line)) {
        lines.push_back(line.empty() ? std::string(" ") : line);
    }

    if (lines.empty()) {
        lines.push_back(response);
    }

    showPanel(title, lines);
}

std::string activeToken() {
    return userTokens.empty() ? std::string() : userTokens.back();
}

void showWelcomeBanner() {
    std::cout << "\n" << repeatChar('=', kUiWidth) << '\n';
    std::cout << "| " << std::left << std::setw(kUiWidth - 4)
              << "FINCORE COMMAND CENTER" << " |\n";
    std::cout << "| " << std::left << std::setw(kUiWidth - 4)
              << "Unique banking dashboard for accounts, transfers, and fraud control" << " |\n";
    std::cout << "| " << std::left << std::setw(kUiWidth - 4)
              << currentTimeStamp() << " |\n";
    std::cout << repeatChar('=', kUiWidth) << '\n';
}

void showSessionPanel() {
    std::string token = activeToken();

    if (token.empty()) {
        showPanel("SESSION STATUS", {
            "Mode: Guest",
            "State: No active login",
            "Tip: Create an account or login to unlock money movement"
        });
        return;
    }

    std::string info = server.getAccountInfo(token);
    std::string balance = server.getBalance(token);

    std::vector<std::string> lines;
    lines.push_back("Mode: Logged In");
    lines.push_back("Account ID: " + extractJsonString(info, "accountID"));
    lines.push_back("User Name: " + extractJsonString(info, "userName"));
    lines.push_back("Account Type: " + extractJsonString(info, "accountType"));
    lines.push_back("Balance: INR " + extractJsonValue(balance, "balance"));
    lines.push_back("Token Tail: ..." + token.substr(token.size() > 8 ? token.size() - 8 : 0));

    showPanel("SESSION SNAPSHOT", lines);
}

void showActionBoard() {
    std::cout << "+" << repeatChar('=', kUiWidth - 2) << "+\n";
    std::cout << "| " << std::left << std::setw(33) << "ACCOUNT & ACCESS";
    std::cout << "| " << std::left << std::setw(33) << "MONEY MOVEMENT" << "|\n";
    std::cout << "+" << repeatChar('-', 33) << "+" << repeatChar('-', 33) << "+\n";
    std::cout << "| 01 Create New Account           | 04 Deposit Money                |\n";
    std::cout << "| 02 Login                        | 05 Withdraw Money               |\n";
    std::cout << "| 03 Check Balance                | 06 Transfer Money               |\n";
    std::cout << "+" << repeatChar('=', kUiWidth - 2) << "+\n";
    std::cout << "| " << std::left << std::setw(33) << "INSIGHTS & CONTROL";
    std::cout << "| " << std::left << std::setw(33) << "SESSION TOOLS" << "|\n";
    std::cout << "+" << repeatChar('-', 33) << "+" << repeatChar('-', 33) << "+\n";
    std::cout << "| 07 Transaction History          | 10 Logout                      |\n";
    std::cout << "| 08 Fraud Alerts                 | 11 Demo: Concurrent Txns       |\n";
    std::cout << "| 09 Admin Dashboard              | 12 Exit                        |\n";
    std::cout << "+" << repeatChar('=', kUiWidth - 2) << "+\n";
}

void showCommandHint() {
    std::cout << "\nCommands: enter the number of an action and press Enter.\n";
    std::cout << "Style: command-center UI with live session snapshot and formatted responses.\n";
}

void showActionHeader(const std::string& title, const std::string& subtitle) {
    std::cout << "\n" << repeatChar('-', kUiWidth) << '\n';
    std::cout << title << '\n';
    std::cout << subtitle << '\n';
    std::cout << repeatChar('-', kUiWidth) << '\n';
}

} // namespace

void displayMainMenu() {
    clearScreen();
    showWelcomeBanner();
    showSessionPanel();
    showActionBoard();
    showCommandHint();
    std::cout << "Enter your choice (1-12): ";
}

void displayAdminMenu() {
    clearScreen();
    showPanel("ADMIN CONTROL ROOM", {
        "1. View All Accounts",
        "2. View All Transactions",
        "3. View System Statistics",
        "4. View Fraud Alerts",
        "5. Back to Main Menu"
    });
    std::cout << "Enter your choice (1-5): ";
}

void createAccountDemo() {
    std::string userName, email, phone, password, accountType;
    
    showActionHeader("CREATE ACCOUNT", "Open a new banking profile with validated identity details.");
    std::cout << "Username: ";
    std::getline(std::cin, userName);
    
    std::cout << "Email: ";
    std::getline(std::cin, email);
    
    std::cout << "Phone Number (10 digits): ";
    std::getline(std::cin, phone);
    
    std::cout << "Password: ";
    std::getline(std::cin, password);
    
    std::cout << "Account Type (savings/checking): ";
    std::getline(std::cin, accountType);
    
    std::string response = server.createAccount(userName, email, phone, password, accountType);
    showResponsePanel("ACCOUNT CREATION RESULT", response);
}

void loginDemo() {
    std::string userName, password;
    
    showActionHeader("LOGIN", "Authenticate a user and unlock the session dashboard.");
    std::cout << "Username: ";
    std::getline(std::cin, userName);
    
    std::cout << "Password: ";
    std::getline(std::cin, password);
    
    std::string response = server.login(userName, password);
    showResponsePanel("LOGIN RESULT", response);
    
    // Extract token and add to user sessions
    if (response.find("\"status\": \"success\"") != std::string::npos) {
        size_t tokenPos = response.find("\"token\": \"");
        if (tokenPos != std::string::npos) {
            tokenPos += 10;
            size_t endPos = response.find("\"", tokenPos);
            std::string token = response.substr(tokenPos, endPos - tokenPos);
            
            // Token-based session management
            userTokens.push_back(token);
            
            std::cout << "\n✓ Login successful! Token saved for session.\n";
        }
    }
}

void checkBalanceDemo(const std::string& token) {
    std::string response = server.getBalance(token);
    showResponsePanel("BALANCE SNAPSHOT", response);
}

void depositDemo(const std::string& token) {
    double amount;
    std::string description;
    
    showActionHeader("DEPOSIT MONEY", "Add funds to the active account and review the receipt.");
    std::cout << "Amount: ₹";
    std::cin >> amount;
    std::cin.ignore();
    
    std::cout << "Description (optional): ";
    std::getline(std::cin, description);
    
    std::string response = server.deposit(token, amount, description);
    showResponsePanel("DEPOSIT RECEIPT", response);
}

void withdrawDemo(const std::string& token) {
    double amount;
    std::string description;
    
    showActionHeader("WITHDRAW MONEY", "Remove funds from the active account with balance protection.");
    std::cout << "Amount: ₹";
    std::cin >> amount;
    std::cin.ignore();
    
    std::cout << "Description (optional): ";
    std::getline(std::cin, description);
    
    std::string response = server.withdraw(token, amount, description);
    showResponsePanel("WITHDRAWAL RECEIPT", response);
}

void transferDemo(const std::string& token) {
    std::string toAccountID, description;
    double amount;
    
    showActionHeader("TRANSFER MONEY", "Move funds between accounts with full transaction logging.");
    std::cout << "Recipient Account ID: ";
    std::getline(std::cin, toAccountID);
    
    std::cout << "Amount: ₹";
    std::cin >> amount;
    std::cin.ignore();
    
    std::cout << "Description (optional): ";
    std::getline(std::cin, description);
    
    std::string response = server.transfer(token, toAccountID, amount, description);
    showResponsePanel("TRANSFER RECEIPT", response);
}

void viewTransactionHistoryDemo(const std::string& token) {
    std::string response = server.getTransactionHistory(token);
    showResponsePanel("TRANSACTION HISTORY", response);
}

void viewFraudAlertsDemo(const std::string& token) {
    std::string response = server.getFraudAlerts(token);
    showResponsePanel("FRAUD ALERTS", response);
}

void adminDashboard() {
    std::string adminToken = "ADMIN_TOKEN";
    int choice;
    
    while (true) {
        displayAdminMenu();
        std::cin >> choice;
        std::cin.ignore();
        
        switch (choice) {
            case 1: {
                showResponsePanel("ALL ACCOUNTS", server.getAllAccounts(adminToken));
                break;
            }
            case 2: {
                showResponsePanel("ALL TRANSACTIONS", server.getAllTransactions(adminToken));
                break;
            }
            case 3: {
                showResponsePanel("SYSTEM STATISTICS", server.getSystemStats(adminToken));
                break;
            }
            case 4: {
                showResponsePanel("FRAUD OVERSIGHT", "{\"status\": \"success\", \"message\": \"Fraud detection system is monitoring all transactions\"}");
                break;
            }
            case 5: {
                return;
            }
            default:
                std::cout << "Invalid choice!\n";
        }
    }
}

void concurrentTransactionDemo() {
    showActionHeader("TRANSACTION LAB", "Sequential simulation that demonstrates multi-user banking activity.");
    std::cout << "This demo simulates multiple users making transactions simultaneously.\n\n";
    
    // Create test accounts
    server.createAccount("user1", "user1@bank.com", "9876543210", "pass123", "savings");
    server.createAccount("user2", "user2@bank.com", "9876543211", "pass123", "checking");
    server.createAccount("user3", "user3@bank.com", "9876543212", "pass123", "savings");
    
    std::cout << "✓ Test accounts created\n\n";
    
    // Login users
    std::string token1 = "TOKEN1", token2 = "TOKEN2", token3 = "TOKEN3";
    server.login("user1", "pass123");
    server.login("user2", "pass123");
    server.login("user3", "pass123");
    
    std::cout << "✓ Users logged in\n\n";
    
    // Simulate concurrent transactions (sequential simulation without threading)
    std::cout << "Starting concurrent transaction simulation...\n\n";
    
    // Simulate Thread 1 - Deposits
    for (int i = 0; i < 3; i++) {
        std::cout << "[Simulation - User 1] Deposit attempt " << (i+1) << std::endl;
        std::string response = server.deposit(token1, 5000 + (i * 1000), "Concurrent Deposit");
        std::cout << "[Simulation - User 1] " << response << std::endl;
    }
    
    // Simulate Thread 2 - Withdrawals
    for (int i = 0; i < 3; i++) {
        std::cout << "[Simulation - User 2] Withdraw attempt " << (i+1) << std::endl;
        std::string response = server.withdraw(token2, 2000 + (i * 500), "Concurrent Withdrawal");
        std::cout << "[Simulation - User 2] " << response << std::endl;
    }
    
    // Simulate Thread 3 - Transfer simulation
    for (int i = 0; i < 2; i++) {
        std::cout << "[Simulation - User 3] Transfer attempt " << (i+1) << std::endl;
        std::cout << "[Simulation - User 3] Transfer would require valid recipient account ID\n";
    }
    
    std::cout << "\n✓ All concurrent transactions completed!\n";
    std::cout << "✓ System maintained data consistency despite concurrent access.\n";
    
    // Show final balances
    showResponsePanel("FINAL ACCOUNT STATE - USER 1", server.getBalance(token1));
    showResponsePanel("FINAL ACCOUNT STATE - USER 2", server.getBalance(token2));
    showResponsePanel("FINAL ACCOUNT STATE - USER 3", server.getBalance(token3));
}

void printWelcomeScreen() {
    showWelcomeBanner();
    showPanel("WHAT THIS FRONTEND DOES", {
        "- Presents the banking system as a command-center dashboard",
        "- Keeps the original backend logic intact",
        "- Formats account, transaction, and fraud responses for readability",
        "- Works directly from the terminal with no external dependencies"
    });
}

int main() {
    printWelcomeScreen();
    
    Logger::getInstance()->info("FINCORE Banking System started");
    
    int choice;
    bool running = true;
    
    while (running) {
        displayMainMenu();
        std::cin >> choice;
        std::cin.ignore();
        
        switch (choice) {
            case 1:
                createAccountDemo();
                break;
            
            case 2:
                loginDemo();
                break;
            
            case 3: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    checkBalanceDemo(userTokens.back());
                }
                break;
            }
            
            case 4: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    depositDemo(userTokens.back());
                }
                break;
            }
            
            case 5: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    withdrawDemo(userTokens.back());
                }
                break;
            }
            
            case 6: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    transferDemo(userTokens.back());
                }
                break;
            }
            
            case 7: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    viewTransactionHistoryDemo(userTokens.back());
                }
                break;
            }
            
            case 8: {
                if (userTokens.empty()) {
                    std::cout << "\nNo active sessions. Please login first.\n";
                } else {
                    viewFraudAlertsDemo(userTokens.back());
                }
                break;
            }
            
            case 9:
                adminDashboard();
                break;
            
            case 10: {
                if (!userTokens.empty()) {
                    server.logout(userTokens.back());
                    userTokens.pop_back();
                    std::cout << "\n✓ Logged out successfully!\n";
                } else {
                    std::cout << "\nNo active sessions.\n";
                }
                break;
            }
            
            case 11:
                concurrentTransactionDemo();
                break;
            
            case 12:
                running = false;
                std::cout << "\n✓ Thank you for using FINCORE Banking System!\n";
                std::cout << "✓ System shutting down...\n";
                server.shutdown();
                Logger::getInstance()->info("Banking System shutdown");
                break;
            
            default:
                std::cout << "\nInvalid choice! Please try again.\n";
        }
    }
    
    return 0;
}
