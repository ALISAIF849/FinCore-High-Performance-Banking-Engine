#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <chrono>
#include <random>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <functional>

namespace Banking {

class Utils {
public:
    // Generate timestamp in format YYYY-MM-DD HH:MM:SS
    static std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return ss.str();
    }

    // Seeds a Mersenne Twister engine using both std::random_device and the
    // high-resolution clock. random_device alone isn't enough here: on some
    // MinGW builds it's a fixed, non-random value, which makes a
    // process-local `static std::mt19937 gen(rd())` produce the exact same
    // first draw every time the process restarts (a real collision this
    // project hit — two accounts ended up with the identical generated ID).
    // Mixing in the clock means each process start gets a different seed
    // even when random_device doesn't.
    static std::mt19937& sharedRandomEngine() {
        static std::mt19937 gen(
            static_cast<unsigned long>(std::chrono::high_resolution_clock::now().time_since_epoch().count())
            ^ std::random_device{}());
        return gen;
    }

    // Generate unique transaction ID
    static std::string generateTransactionID() {
        static std::uniform_int_distribution<> dis(100000, 999999);

        std::stringstream ss;
        ss << "TXN" << dis(sharedRandomEngine()) << "_" << getCurrentTimestamp();
        return ss.str();
    }

    // Generate unique account ID
    static std::string generateAccountID() {
        static std::uniform_int_distribution<> dis(10000000, 99999999);
        return "ACC" + std::to_string(dis(sharedRandomEngine()));
    }

    // Simple password hashing (for demo - use bcrypt in production)
    static std::string hashPassword(const std::string& password) {
        std::string hashed = password;
        std::hash<std::string> hasher;
        size_t hashValue = hasher(password);
        return "HASH_" + std::to_string(hashValue);
    }

    // Verify password
    static bool verifyPassword(const std::string& password, const std::string& hash) {
        return hashPassword(password) == hash;
    }

    // Format currency
    static std::string formatCurrency(double amount) {
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2) << "₹" << amount;
        return ss.str();
    }

    // Validate email
    static bool isValidEmail(const std::string& email) {
        size_t atPos = email.find('@');
        return atPos != std::string::npos && atPos > 0 && atPos < email.length() - 1;
    }

    // Validate phone number
    static bool isValidPhone(const std::string& phone) {
        return phone.length() == 10 && std::all_of(phone.begin(), phone.end(), ::isdigit);
    }

    // Generate JWT-like token (simple version)
    static std::string generateToken(const std::string& userID) {
        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << userID << "_" << timestamp << "_" << rand();
        return ss.str();
    }
};

} // namespace Banking

#endif // UTILS_H
