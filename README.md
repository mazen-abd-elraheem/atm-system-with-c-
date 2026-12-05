# Bank Account & ATM Transaction Simulator (C++17)

An interactive **Bank Account & ATM Transaction Simulator** written in C++17 demonstrating Object-Oriented Programming (abstraction, inheritance, runtime polymorphism), operator overloading, input validation, custom exceptions, file persistence, and timestamped audit logging.

---

## Project Structure

```text
.
├── CMakeLists.txt
├── README.md
├── build_vs/Release/
│   ├── atm_gui.exe           # Prebuilt Windows Desktop GUI
│   ├── atm_simulator.exe     # Prebuilt Console CLI
│   └── test_bank_system.exe  # Prebuilt Unit Test Runner
├── include/
│   ├── ATM.hpp
│   ├── Account.hpp
│   ├── AuditLogger.hpp
│   ├── CheckingAccount.hpp
│   ├── Exceptions.hpp
│   ├── SavingsAccount.hpp
│   ├── Transaction.hpp
│   ├── Utils.hpp
│   └── gui/
│       ├── ATMWindow.hpp
│       └── Theme.hpp
├── src/
│   ├── ATM.cpp
│   ├── Account.cpp
│   ├── AuditLogger.cpp
│   ├── CheckingAccount.cpp
│   ├── SavingsAccount.cpp
│   ├── Transaction.cpp
│   ├── Utils.cpp
│   ├── main.cpp
│   └── gui/
│       ├── ATMWindow.cpp
│       └── main_gui.cpp
├── tests/
│   └── test_bank_system.cpp
└── docs/
    ├── class_diagram.md
    ├── class_diagram.puml
    └── user_test_script.md
```

---

## Key Features

1. **OOP Architecture & Polymorphism**
   - **`Account` (Abstract Base Class)**: Holds `accountNumber_`, `accountHolderName_`, `balance_`, `pin_`, `failedPinAttempts_`, and `locked_`; defines pure virtual `withdraw()`, `getAccountType()`, and `serialize()`, plus virtual `deposit()`, `formatSummary()`, and `displayDetails()`.
   - **`SavingsAccount`**: Enforces a `500.00 EGP` minimum balance floor during withdrawals/transfers and supports monthly/annual compound interest (`5.00% APR` default).
   - **`CheckingAccount`**: Provides an overdraft credit limit up to `-1,000.00 EGP` with a `35.00 EGP` flat overdraft fee whenever a withdrawal or transfer enters or extends an overdraft.
   - **`ATM`**: Central controller managing authentication, account creation, deposits, withdrawals, atomic transfers, mini-statements, account comparisons, admin management, and disk persistence.

2. **Operator Overloading**
   - `operator<<`: Formats account summaries and balances in `EGP`.
   - `operator==` / `operator!=`: Compares account identity by account number (prevents duplicate accounts and self-transfers).
   - `operator<` / `operator>` / `operator<=` / `operator>=`: Compares account balances.

3. **Validation & Custom Exceptions**
   - Custom exception hierarchy inheriting `std::runtime_error` (`BankException`, `InsufficientFundsException`, `InvalidAmountException`, `InvalidPinException`, `AccountLockedException`, `AccountNotFoundException`, `DuplicateAccountException`, `InvalidInputException`, `PersistenceException`).
   - Strict numeric parsing rejects non-numeric inputs safely.
   - 3 consecutive incorrect PIN attempts lock the account and persist the locked state across restarts until unlocked by an administrator.

4. **Persistence & Audit Logging**
   - **`accounts.txt`**: Persists all accounts, balances, failed PIN attempt counts, and lock flags.
   - **`transactions.txt`**: Persists transaction records used for each account's Mini-Statement.
   - **`audit.txt`**: Appends timestamped `[YYYY-MM-DD HH:MM:SS] [SUCCESS|FAILED] [EVENT]` entries for every login, lockout, unlock, admin edit, deposit, withdrawal, transfer, account creation, and validation failure.

5. **Responsive White & Navy Windows Desktop GUI (`atm_gui.exe`)**
   - Built with C++17 + **Win32 API & GDI+** (zero external dependencies) with DPI-aware scaling, double-buffered rendering, and a clean white and deep navy blue theme.
   - Shares the same `bank_core` library and data files (`accounts.txt`, `transactions.txt`, `audit.txt`) as the console application (`atm_simulator.exe`).

---

## Quick Start (Prebuilt Binaries)

Run directly from the repository root in PowerShell:

```powershell
# Launch the Desktop GUI
.\build_vs\Release\atm_gui.exe

# Or launch the Console CLI
.\build_vs\Release\atm_simulator.exe

# Or run the Unit Tests
.\build_vs\Release\test_bank_system.exe
```

---

## Build from Source

### Option 1: Visual Studio 2022 / MSVC + CMake (Recommended on Windows)

```powershell
cmake -B build_vs -G "Visual Studio 17 2022"
cmake --build build_vs --config Release
ctest --test-dir build_vs -C Release --output-on-failure
```

### Option 2: CMake + Ninja (MinGW64 / UCRT64 with C++17 `<filesystem>`)

```powershell
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

---

## Team & Default Demo Accounts

On first run (when `accounts.txt` does not exist), the simulator seeds five team accounts:

| Account # | Type | Holder | PIN | Initial Balance |
| :--- | :--- | :--- | :--- | :--- |
| `1001` | Savings | مازن عبد الرحيم محمد | `1234` | `5,000.00 EGP` |
| `2001` | Checking | منه محمد علي عبد اللطيف | `4321` | `1,500.00 EGP` |
| `1002` | Savings | أحمد شريف عبد الصانع | `5678` | `2,500.00 EGP` |
| `2002` | Checking | آيه مصطفي السيد | `2468` | `3,000.00 EGP` |
| `1003` | Savings | يوستينا عماد ميخائيل | `1357` | `4,200.00 EGP` |

- **Administrator PIN**: `9999`

---

## User Guide

### 1. Customer Sign In
1. Open `atm_gui.exe`. You start on the **ATM Sign In** tab.
2. Enter your **Account Number** and **4-Digit PIN** using your keyboard or the on-screen **PIN Keypad**, or click any card under **Team Demo Accounts (Click to Fill)** to auto-fill the account number.
3. Click **Sign In to ATM** (or press `Enter`).
4. Entering an incorrect PIN 3 times in a row locks the account until an administrator unlocks it.

### 2. Customer Banking Operations
Once signed in, use the left sidebar to switch between tabs:

- **Overview & Details**: Displays your current balance, account summary, account policy rules (minimum balance or overdraft limit), recent transactions, and quick-action buttons.
- **Deposit Funds**: Enter a positive amount or click a quick-amount chip (`+100` to `+5000 EGP`) and click **Confirm Cash Deposit**.
- **Withdraw Funds**: Enter an amount or select a preset. Savings accounts cannot drop below `500.00 EGP`; Checking accounts can use up to `1,000.00 EGP` overdraft (with a `35.00 EGP` fee when triggered).
- **Transfer Funds**: Enter a destination account number (or click a quick-select destination pill), enter the transfer amount, and click **Execute Transfer**. Self-transfers are blocked automatically.
- **Mini-Statement**: Shows the last 10 transactions (`TIMESTAMP`, `TYPE`, `AMOUNT`, `BALANCE`, `DETAILS`). Transfers display the counterparty's full name and account number (e.g., `From مازن عبد الرحيم محمد (#1001)`).
- **Savings Interest**: Available for Savings accounts. Previews `5.00% APR` monthly (`1/12 yr`) and annual (`1 yr`) interest and lets you apply either immediately.
- **Sign Out / Switch**: Ends the current customer session and returns to the sign-in screen.

### 3. Administrator Mode
1. On the pre-login sidebar, select **Admin Sign In**.
2. Enter the Administrator PIN (default: `9999`) via keyboard or the PIN keypad and click **Sign In as Administrator**.
3. Inside the Admin workspace, you have five management tabs:
   - **Users & Edit**: Lists all registered accounts with their number, type, holder name, balance, and lock status. Click any user row to load it into the **Edit Account** panel on the right, where you can update the **Account Holder Name**, **4-Digit PIN**, **Balance (EGP)**, or toggle **Lock / Unlock Account**.
   - **Create Account**: Choose **Savings Account** or **Checking Account**, fill in the new account number (3–12 digits), holder name, 4-digit PIN, and initial deposit, then click **Open Account**.
   - **Compare Accounts**: Enter two account numbers to compare their identity (`==`) and balances (`<` / `>`).
   - **Unlock Account**: Enter a locked account number (or click a locked account chip) and click **Unlock Account** to reset failed PIN attempts and restore access.
   - **Audit Log**: Browse timestamped security and transaction logs from `audit.txt`, filter by **All Events** or **Failed Only**, and scroll with the mouse wheel or **Up / Down** buttons.
4. Click **Sign Out Admin** at the bottom of the sidebar when finished.

---

## Documentation

- **Class Diagram**: [`docs/class_diagram.md`](docs/class_diagram.md) and [`docs/class_diagram.puml`](docs/class_diagram.puml)
- **User Test Script**: [`docs/user_test_script.md`](docs/user_test_script.md)
