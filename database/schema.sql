# FINCORE Database Schema
# High-Performance Banking Transaction System

-- ==============================================
-- ACCOUNTS TABLE
-- ==============================================
CREATE TABLE accounts (
    accountID VARCHAR(20) PRIMARY KEY,
    userName VARCHAR(100) NOT NULL UNIQUE,
    email VARCHAR(100) NOT NULL UNIQUE,
    phoneNumber VARCHAR(10) NOT NULL,
    passwordHash VARCHAR(255) NOT NULL,
    balance DECIMAL(15, 2) NOT NULL DEFAULT 0.00,
    accountType VARCHAR(20) NOT NULL,  -- 'savings', 'checking'
    isActive BOOLEAN NOT NULL DEFAULT 1,
    createdAt TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updatedAt TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    failedLoginAttempts INT NOT NULL DEFAULT 0,
    isLocked BOOLEAN NOT NULL DEFAULT 0,
    lockedUntil TIMESTAMP NULL,
    
    INDEX idx_userName (userName),
    INDEX idx_email (email),
    INDEX idx_isActive (isActive)
);

-- ==============================================
-- TRANSACTIONS TABLE
-- ==============================================
CREATE TABLE transactions (
    transactionID VARCHAR(50) PRIMARY KEY,
    fromAccount VARCHAR(20),
    toAccount VARCHAR(20),
    transactionType VARCHAR(20) NOT NULL,  -- 'DEPOSIT', 'WITHDRAWAL', 'TRANSFER'
    transactionStatus VARCHAR(20) NOT NULL,  -- 'PENDING', 'COMPLETED', 'FAILED'
    amount DECIMAL(15, 2) NOT NULL,
    balanceBefore DECIMAL(15, 2),
    balanceAfter DECIMAL(15, 2),
    timestamp TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    description TEXT,
    remarks TEXT,
    
    FOREIGN KEY (fromAccount) REFERENCES accounts(accountID),
    FOREIGN KEY (toAccount) REFERENCES accounts(accountID),
    INDEX idx_fromAccount (fromAccount),
    INDEX idx_toAccount (toAccount),
    INDEX idx_timestamp (timestamp),
    INDEX idx_type (transactionType)
);

-- ==============================================
-- FRAUD ALERTS TABLE
-- ==============================================
CREATE TABLE fraudAlerts (
    alertID INT AUTO_INCREMENT PRIMARY KEY,
    accountID VARCHAR(20) NOT NULL,
    reason TEXT NOT NULL,
    riskLevel VARCHAR(20) NOT NULL,  -- 'LOW', 'MEDIUM', 'HIGH', 'CRITICAL'
    timestamp TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    isResolved BOOLEAN NOT NULL DEFAULT 0,
    resolvedAt TIMESTAMP NULL,
    
    FOREIGN KEY (accountID) REFERENCES accounts(accountID),
    INDEX idx_accountID (accountID),
    INDEX idx_riskLevel (riskLevel),
    INDEX idx_timestamp (timestamp),
    INDEX idx_isResolved (isResolved)
);

-- ==============================================
-- AUDIT LOG TABLE
-- ==============================================
CREATE TABLE auditLog (
    logID INT AUTO_INCREMENT PRIMARY KEY,
    accountID VARCHAR(20),
    action VARCHAR(100) NOT NULL,
    details TEXT,
    ipAddress VARCHAR(45),
    timestamp TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    
    FOREIGN KEY (accountID) REFERENCES accounts(accountID),
    INDEX idx_accountID (accountID),
    INDEX idx_action (action),
    INDEX idx_timestamp (timestamp)
);

-- ==============================================
-- SESSIONS TABLE
-- ==============================================
CREATE TABLE sessions (
    sessionID VARCHAR(100) PRIMARY KEY,
    accountID VARCHAR(20) NOT NULL,
    token VARCHAR(255) NOT NULL,
    loginTime TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    lastActivity TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    isActive BOOLEAN NOT NULL DEFAULT 1,
    ipAddress VARCHAR(45),
    userAgent VARCHAR(255),
    
    FOREIGN KEY (accountID) REFERENCES accounts(accountID),
    INDEX idx_accountID (accountID),
    INDEX idx_token (token),
    INDEX idx_isActive (isActive)
);

-- ==============================================
-- QUERIES FOR COMMON OPERATIONS
-- ==============================================

-- Get account balance
-- SELECT balance FROM accounts WHERE accountID = ?;

-- Get transaction history
-- SELECT * FROM transactions WHERE fromAccount = ? OR toAccount = ? ORDER BY timestamp DESC;

-- Get fraud alerts
-- SELECT * FROM fraudAlerts WHERE accountID = ? ORDER BY timestamp DESC;

-- Get system statistics
-- SELECT COUNT(*) as totalAccounts, SUM(balance) as totalBalance FROM accounts WHERE isActive = 1;

-- ==============================================
-- STORED PROCEDURES (Optional)
-- ==============================================

-- Transfer money between accounts (ACID compliant)
DELIMITER //
CREATE PROCEDURE transferMoney(
    IN fromAccountID VARCHAR(20),
    IN toAccountID VARCHAR(20),
    IN amount DECIMAL(15, 2)
)
BEGIN
    START TRANSACTION;
    
    -- Deduct from source account
    UPDATE accounts SET balance = balance - amount WHERE accountID = fromAccountID;
    
    -- Add to destination account
    UPDATE accounts SET balance = balance + amount WHERE accountID = toAccountID;
    
    -- Log transaction
    INSERT INTO transactions (transactionID, fromAccount, toAccount, transactionType, transactionStatus, amount, timestamp)
    VALUES (CONCAT('TXN', UNIX_TIMESTAMP()), fromAccountID, toAccountID, 'TRANSFER', 'COMPLETED', amount, NOW());
    
    COMMIT;
END//
DELIMITER ;
