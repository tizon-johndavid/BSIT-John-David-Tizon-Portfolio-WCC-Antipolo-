// MANG DELFIN SIOMAI HOUSE
// POINT OF SALE SYSTEM

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <ctime>

using namespace std;

// -----------------------------
// CONSTANTS
// -----------------------------

const int DISCOUNT_PERCENT = 20;   // Senior Citizen / PWD discount
const int LOW_STOCK_LEVEL  = 5;    // Servings left that trigger a LOW label

// -----------------------------
// DATA STRUCTURES
// -----------------------------

struct Product {
    string code;
    string name;
    string category;
    string servingDescription;
    int unitsPerServing;
    string unitName;
    int priceCentavos;
    int stock; // Available servings (not individual pieces).
};

struct Order {
    Product product;
    int quantity; // Servings the customer ordered.
};

struct PaymentInfo {
    string method; // CASH, CREDIT CARD, DEBIT CARD, GCASH, MAYA
    string detail; // Card ending / wallet number and reference
    int paid;      // Amount received
    int change;
};

struct SalesSummary {
    int transactions = 0;
    int servingsSold = 0;
    long long gross = 0;
    long long discounts = 0;
    long long net = 0;
    long long cash = 0;
    long long card = 0;
    long long ewallet = 0;
};

// Menu items. Prices (centavos) and available servings are sample values.
vector<Product> products = {
    {"01", "PORK SIOMAI",        "SIOMAI",   "4 pcs",     4, "pcs",     3500, 60},
    {"02", "JAPANESE SIOMAI",    "SIOMAI",   "4 pcs",     4, "pcs",     4500, 50},
    {"03", "BEEF SIOMAI",        "SIOMAI",   "4 pcs",     4, "pcs",     4000, 45},
    {"04", "CHICKEN SIOMAI",     "SIOMAI",   "4 pcs",     4, "pcs",     3500, 55},
    {"05", "EXTRA RICE",         "ADD-ONS",  "1 cup",     1, "cup",     1500, 50},
    {"06", "EXTRA CHILI SAUCE",  "ADD-ONS",  "1 serving", 1, "serving",  500, 40},
    {"07", "GULAMAN",            "DRINKS",   "8 fl oz",   1, "cup",     1500, 40},
    {"08", "BOTTLED WATER",      "DRINKS",   "500 ml",    1, "bottle",  2000, 65}
};

// -----------------------------
// GENERAL HELPER FUNCTIONS
// -----------------------------

void clearScreen() {
    // ANSI clear-screen sequence. Remove this line if the terminal does not support it.
    cout << "\033[2J\033[H";
}

string trim(const string& text) {
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

string readLine(const string& prompt) {
    string value;
    cout << prompt;
    if (!getline(cin, value)) {
        cout << "\n\nInput closed. Exiting the system.\n";
        exit(0);
    }
    return trim(value);
}

void pauseScreen() {
    readLine("\nPress ENTER to continue...");
}

bool isAllDigits(const string& text) {
    if (text.empty()) return false;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

bool isBackKey(const string& text) {
    return text == "x" || text == "X";
}

string moneyText(long long centavos) {
    ostringstream output;
    output << "PHP " << fixed << setprecision(2) << (centavos / 100.0);
    return output.str();
}

string zeroPad(long long number, int width) {
    string text = to_string(number);
    while ((int)text.size() < width) text = "0" + text;
    return text;
}

// Reads a whole number (digits only, no signs or extra characters).
bool readInteger(const string& prompt, int& value) {
    string line = readLine(prompt);
    if (!isAllDigits(line) || line.size() > 9) return false;
    value = stoi(line);
    return true;
}

// Repeats until the cashier answers Y or N.
bool readYesNo(const string& prompt) {
    while (true) {
        string answer = readLine(prompt);
        if (answer == "Y" || answer == "y") return true;
        if (answer == "N" || answer == "n") return false;
        cout << "Invalid answer. Please type Y for Yes or N for No.\n";
    }
}

// Accepts 100, 100.5, 100.50. Rejects negatives, commas, letters,
// more than two decimals, and amounts beyond the limit.
bool parseMoneyToCentavos(const string& input, int& centavos) {
    if (input.empty()) return false;

    size_t decimalPoint = input.find('.');
    if (decimalPoint != string::npos &&
        input.find('.', decimalPoint + 1) != string::npos) {
        return false;
    }

    string pesosText = (decimalPoint == string::npos) ? input : input.substr(0, decimalPoint);
    string centsText = (decimalPoint == string::npos) ? "" : input.substr(decimalPoint + 1);

    if (pesosText.empty() && centsText.empty()) return false;
    if (pesosText.empty()) pesosText = "0";
    if (centsText.size() > 2) return false;

    for (char c : pesosText) if (c < '0' || c > '9') return false;
    for (char c : centsText) if (c < '0' || c > '9') return false;

    if (centsText.size() == 1) centsText += "0";
    else if (centsText.empty()) centsText = "00";

    if (pesosText.size() > 8) return false; // Maximum of PHP 99,999,999.99
    long long pesos = stoll(pesosText);
    long long total = pesos * 100 + stoi(centsText);

    centavos = static_cast<int>(total);
    return true;
}

// Lets the cashier type "1" instead of "01".
string normalizeCode(const string& code) {
    if (code.size() == 1 && code[0] >= '0' && code[0] <= '9') return "0" + code;
    return code;
}

Product* findProduct(vector<Product>& catalog, const string& code) {
    for (Product& product : catalog) {
        if (product.code == code) return &product;
    }
    return nullptr;
}

int findOrderIndex(const vector<Order>& orderList, const string& code) {
    for (size_t i = 0; i < orderList.size(); ++i) {
        if (orderList[i].product.code == code) return static_cast<int>(i);
    }
    return -1;
}

int calculateSubtotal(const vector<Order>& orderList) {
    int subtotal = 0;
    for (const Order& order : orderList) {
        subtotal += order.product.priceCentavos * order.quantity;
    }
    return subtotal;
}

int countServings(const vector<Order>& orderList) {
    int servings = 0;
    for (const Order& order : orderList) servings += order.quantity;
    return servings;
}

// Returns every ordered serving to the menu's available servings.
void restoreStock(const vector<Order>& orderList, vector<Product>& catalog) {
    for (const Order& order : orderList) {
        Product* product = findProduct(catalog, order.product.code);
        if (product != nullptr) product->stock += order.quantity;
    }
}

string currentDateTime() {
    time_t now = time(nullptr);
    char buffer[32];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", localtime(&now));
    return buffer;
}

// -----------------------------
// MENU DISPLAY
// -----------------------------

string availabilityText(int stock) {
    if (stock <= 0) return "SOLD OUT";
    if (stock <= LOW_STOCK_LEVEL) return to_string(stock) + " (LOW)";
    return to_string(stock);
}

void displayProductTable(const vector<Product>& catalog) {
    cout << left
         << setw(7)  << "CODE"
         << setw(24) << "PRODUCT"
         << setw(16) << "SERVING"
         << right
         << setw(12) << "PRICE"
         << setw(14) << "AVAILABLE"
         << "\n";
    cout << string(73, '-') << "\n";

    string currentCategory;
    for (const Product& product : catalog) {
        if (product.category != currentCategory) {
            currentCategory = product.category;
            cout << "\n[" << currentCategory << "]\n";
        }
        cout << left
             << setw(7)  << product.code
             << setw(24) << product.name
             << setw(16) << product.servingDescription
             << right
             << setw(12) << moneyText(product.priceCentavos)
             << setw(14) << availabilityText(product.stock)
             << "\n";
    }
    cout << "\nNOTE: Availability is counted per serving. It decreases when a customer orders\n"
         << "an item and returns when the item is removed or the order is cancelled.\n";
}

void viewProducts(const vector<Product>& catalog) {
    clearScreen();
    cout << "===============================================\n";
    cout << "          MANG DELFIN SIOMAI HOUSE\n";
    cout << "         MENU AND AVAILABLE SERVINGS\n";
    cout << "===============================================\n\n";
    displayProductTable(catalog);
    pauseScreen();
}

void displayOrder(const vector<Order>& orderList, const string& serviceType) {
    cout << "Service type: " << serviceType << "\n\n";
    cout << left
         << setw(7)  << "CODE"
         << setw(24) << "ITEM ORDERED"
         << right
         << setw(9)  << "QTY"
         << setw(15) << "UNIT PRICE"
         << setw(15) << "AMOUNT"
         << "\n";
    cout << string(70, '-') << "\n";

    if (orderList.empty()) {
        cout << "No items ordered yet.\n";
        return;
    }

    for (const Order& order : orderList) {
        int amount = order.product.priceCentavos * order.quantity;
        cout << left
             << setw(7)  << order.product.code
             << setw(24) << order.product.name
             << right
             << setw(9)  << order.quantity
             << setw(15) << moneyText(order.product.priceCentavos)
             << setw(15) << moneyText(amount)
             << "\n";
        cout << "       Serving: " << order.product.servingDescription
             << " x " << order.quantity << "\n";
    }

    cout << string(70, '-') << "\n";
    cout << left << "Total servings ordered: " << countServings(orderList) << "\n";
    cout << right << setw(55) << "SUBTOTAL: "
         << moneyText(calculateSubtotal(orderList)) << "\n";
}

// -----------------------------
// ORDER MANAGEMENT
// -----------------------------

// Adds an item to the CUSTOMER'S ORDER. The menu's available servings go down.
void addItemToOrder(vector<Order>& orderList, vector<Product>& catalog) {
    clearScreen();
    cout << "========== ADD ITEM TO CUSTOMER ORDER ==========\n\n";
    displayProductTable(catalog);

    string code = normalizeCode(readLine("\nEnter the product code the customer wants (X to go back): "));
    if (isBackKey(code)) return;

    Product* selected = findProduct(catalog, code);
    if (selected == nullptr) {
        cout << "\nInvalid product code. Please enter a code shown in the menu (01 to 08).\n";
        pauseScreen();
        return;
    }

    if (selected->stock <= 0) {
        cout << "\n" << selected->name << " is SOLD OUT and cannot be ordered.\n";
        pauseScreen();
        return;
    }

    cout << "\nSelected: " << selected->name
         << " (" << selected->servingDescription << ")"
         << "\nPrice per serving: " << moneyText(selected->priceCentavos)
         << "\nServings available: " << selected->stock << "\n";

    int quantity;
    if (!readInteger("How many servings does the customer want? ", quantity) ||
        quantity <= 0 || quantity > selected->stock) {
        cout << "\nInvalid quantity. Enter a whole number from 1 to "
             << selected->stock << " (no letters, decimals, or negative numbers).\n";
        pauseScreen();
        return;
    }

    int existingIndex = findOrderIndex(orderList, code);
    if (existingIndex >= 0) {
        orderList[existingIndex].quantity += quantity;
    } else {
        orderList.push_back({*selected, quantity});
    }

    selected->stock -= quantity; // Reserved for this customer's order.

    cout << "\nAdded to order: " << quantity << " x " << selected->name << ".\n";
    pauseScreen();
}

void removeItemFromOrder(vector<Order>& orderList, vector<Product>& catalog,
                         const string& serviceType) {
    clearScreen();
    cout << "======== REMOVE ITEM FROM CUSTOMER ORDER ========\n\n";
    displayOrder(orderList, serviceType);

    if (orderList.empty()) {
        cout << "\nThere is nothing in the order to remove.\n";
        pauseScreen();
        return;
    }

    string code = normalizeCode(readLine("\nEnter the product code to remove from the order (X to go back): "));
    if (isBackKey(code)) return;

    int index = findOrderIndex(orderList, code);
    if (index < 0) {
        cout << "\nThat product code is not in the current order.\n";
        pauseScreen();
        return;
    }

    int orderedQuantity = orderList[index].quantity;
    int quantity;
    if (!readInteger("How many servings to remove? ", quantity) ||
        quantity <= 0 || quantity > orderedQuantity) {
        cout << "\nInvalid quantity. Enter a whole number from 1 to "
             << orderedQuantity << ".\n";
        pauseScreen();
        return;
    }

    Product* product = findProduct(catalog, code);
    if (product != nullptr) product->stock += quantity;

    string name = orderList[index].product.name;
    orderList[index].quantity -= quantity;
    if (orderList[index].quantity == 0) {
        orderList.erase(orderList.begin() + index);
    }

    cout << "\nRemoved from order: " << quantity << " x " << name << ".\n";
    pauseScreen();
}

// Returns true only when the whole order was actually cancelled.
bool cancelOrder(vector<Order>& orderList, vector<Product>& catalog) {
    if (orderList.empty()) {
        cout << "\nThere is no order to cancel.\n";
        pauseScreen();
        return false;
    }

    if (!readYesNo("\nCancel this entire order? (Y/N): ")) {
        cout << "\nCancellation stopped. The order is unchanged.\n";
        pauseScreen();
        return false;
    }

    restoreStock(orderList, catalog);
    orderList.clear();
    cout << "\nOrder cancelled. All servings were returned to the menu.\n";
    pauseScreen();
    return true;
}

// -----------------------------
// RECEIPT
// -----------------------------

void printReceipt(const vector<Order>& orderList, const string& serviceType,
                  const string& cashier, int transactionNumber,
                  int subtotal, int discount, const string& discountLabel,
                  int total, const PaymentInfo& payment) {
    clearScreen();
    const string line(40, '-'), bar(40, '=');

    cout << bar << "\n";
    cout << "        MANG DELFIN SIOMAI HOUSE\n";
    cout << "              SALES RECEIPT\n";
    cout << bar << "\n";
    cout << "Transaction No.: " << zeroPad(transactionNumber, 4) << "\n";
    cout << "Date/Time      : " << currentDateTime() << "\n";
    cout << "Cashier        : " << cashier << "\n";
    cout << "Service        : " << serviceType << "\n";
    cout << line << "\n";

    cout << left << setw(20) << "ITEM" << right << setw(5) << "QTY" << setw(15) << "AMOUNT" << "\n";
    cout << line << "\n";

    for (const Order& order : orderList) {
        cout << left << setw(20) << order.product.name
             << right << setw(5) << order.quantity
             << setw(15) << moneyText(order.product.priceCentavos * order.quantity) << "\n";
        cout << "  " << order.product.servingDescription << " per serving @ "
             << moneyText(order.product.priceCentavos) << "\n";
    }

    cout << line << "\n";
    cout << left << setw(25) << "SUBTOTAL:" << right << setw(15) << moneyText(subtotal) << "\n";
    if (discount > 0) {
        cout << left << setw(25) << ("DISCOUNT " + to_string(DISCOUNT_PERCENT) + "%:")
             << right << setw(15) << ("-" + moneyText(discount)) << "\n";
        cout << "  " << discountLabel << "\n";
    }
    cout << left << setw(25) << "TOTAL:" << right << setw(15) << moneyText(total) << "\n";
    cout << line << "\n";
    cout << "PAYMENT METHOD : " << payment.method << "\n";
    if (!payment.detail.empty()) cout << "  " << payment.detail << "\n";
    cout << left << setw(25) << "AMOUNT PAID:" << right << setw(15) << moneyText(payment.paid) << "\n";
    cout << left << setw(25) << "CHANGE:" << right << setw(15) << moneyText(payment.change) << "\n";
    cout << line << "\n";
    cout << "VAT (12%) included in total: " << moneyText((long long)total * 12 / 112) << "\n";
    cout << bar << "\n";
    cout << "       THANK YOU FOR YOUR VISIT!\n";
    cout << bar << "\n";

    pauseScreen();
}

// -----------------------------
// PAYMENT MODES
// -----------------------------

// Each payment function returns true when the payment is completed,
// or false when the cashier chooses to go back to the payment menu.

bool payByCash(int total, PaymentInfo& payment) {
    while (true) {
        string input = readLine("Enter cash received in PHP (X to go back): ");
        if (isBackKey(input)) return false;

        int cash;
        if (!parseMoneyToCentavos(input, cash)) {
            cout << "Invalid amount. Use numbers only, such as 200 or 200.50 (maximum 2 decimals).\n";
            continue;
        }
        if (cash < total) {
            cout << "Insufficient cash. The customer still needs to give "
                 << moneyText(total - cash) << ".\n";
            continue;
        }
        payment = {"CASH", "", cash, cash - total};
        return true;
    }
}

string cleanNumber(const string& text) {
    string result;
    for (char c : text) if (c != ' ' && c != '-') result += c;
    return result;
}

bool validExpiry(const string& expiry) {
    if (expiry.size() != 5 || expiry[2] != '/') return false;
    string mm = expiry.substr(0, 2), yy = expiry.substr(3, 2);
    if (!isAllDigits(mm) || !isAllDigits(yy)) return false;

    int month = stoi(mm), year = 2000 + stoi(yy);
    if (month < 1 || month > 12) return false;

    time_t now = time(nullptr);
    tm* local = localtime(&now);
    int currentYear = local->tm_year + 1900, currentMonth = local->tm_mon + 1;

    // Card is valid through the end of its expiry month.
    return !(year < currentYear || (year == currentYear && month < currentMonth));
}

// Card payment is simulated. The full card number and CVV are never stored or printed.
bool payByCard(int total, int transactionNumber, PaymentInfo& payment) {
    cout << "\n[1] CREDIT CARD\n[2] DEBIT CARD\n[0] BACK\n\n";
    int type;
    while (true) {
        if (!readInteger("Select card type: ", type) || type > 2) {
            cout << "Invalid choice. Please select 0, 1, or 2.\n";
            continue;
        }
        break;
    }
    if (type == 0) return false;
    string cardType = (type == 1) ? "CREDIT CARD" : "DEBIT CARD";

    string number;
    while (true) {
        string input = readLine("Enter 16-digit card number (X to go back): ");
        if (isBackKey(input)) return false;
        number = cleanNumber(input);
        if (number.size() == 16 && isAllDigits(number)) break;
        cout << "Invalid card number. It must contain exactly 16 digits.\n";
    }

    while (true) {
        string expiry = readLine("Enter expiry date as MM/YY (X to go back): ");
        if (isBackKey(expiry)) return false;
        if (validExpiry(expiry)) break;
        cout << "Invalid or expired card. Use the format MM/YY, for example 08/29.\n";
    }

    while (true) {
        string cvv = readLine("Enter 3-digit security code (X to go back): ");
        if (isBackKey(cvv)) return false;
        if (cvv.size() == 3 && isAllDigits(cvv)) break;
        cout << "Invalid security code. It must contain exactly 3 digits.\n";
    }

    if (!readYesNo("\nCharge " + moneyText(total) + " to this card? (Y/N): ")) {
        cout << "Card payment stopped.\n";
        return false;
    }

    string approval = "APR-" + zeroPad(transactionNumber, 4) + zeroPad(time(nullptr) % 10000, 4);
    cout << "\nCard payment APPROVED. Approval code: " << approval << "\n";
    payment = {cardType, "Card ending " + number.substr(12) + ", Approval " + approval, total, 0};
    return true;
}

bool payByEWallet(int total, PaymentInfo& payment) {
    cout << "\n[1] GCASH\n[2] MAYA\n[0] BACK\n\n";
    int choice;
    while (true) {
        if (!readInteger("Select e-wallet: ", choice) || choice > 2) {
            cout << "Invalid choice. Please select 0, 1, or 2.\n";
            continue;
        }
        break;
    }
    if (choice == 0) return false;
    string wallet = (choice == 1) ? "GCASH" : "MAYA";

    string mobile;
    while (true) {
        mobile = readLine("Enter 11-digit mobile number (09XXXXXXXXX, X to go back): ");
        if (isBackKey(mobile)) return false;
        if (mobile.size() == 11 && isAllDigits(mobile) && mobile.substr(0, 2) == "09") break;
        cout << "Invalid mobile number. It must have 11 digits and start with 09.\n";
    }

    string reference;
    while (true) {
        reference = readLine("Enter wallet reference number, 6 to 13 digits (X to go back): ");
        if (isBackKey(reference)) return false;
        if (reference.size() >= 6 && reference.size() <= 13 && isAllDigits(reference)) break;
        cout << "Invalid reference number. Use 6 to 13 digits only.\n";
    }

    if (!readYesNo("\nConfirm that " + moneyText(total) + " was received in " + wallet + "? (Y/N): ")) {
        cout << "E-wallet payment stopped.\n";
        return false;
    }

    string masked = mobile.substr(0, 4) + "****" + mobile.substr(8);
    payment = {wallet, masked + ", Ref " + reference, total, 0};
    return true;
}

// Asks for the Senior Citizen / PWD discount. Returns the discount in centavos.
int askDiscount(int subtotal, string& label) {
    label = "";
    if (!readYesNo("Senior Citizen / PWD customer? Apply " + to_string(DISCOUNT_PERCENT) + "% discount (Y/N): ")) {
        return 0;
    }

    while (true) {
        string id = readLine("Enter Senior Citizen / PWD ID number (X to skip discount): ");
        if (isBackKey(id)) return 0;
        bool valid = id.size() >= 4 && id.size() <= 20;
        for (char c : id) {
            if (!isalnum(static_cast<unsigned char>(c)) && c != '-') valid = false;
        }
        if (valid) {
            label = "Senior/PWD ID: " + id;
            return (subtotal * DISCOUNT_PERCENT + 50) / 100;
        }
        cout << "Invalid ID. Use 4 to 20 letters, numbers, or dashes.\n";
    }
}

bool processCheckout(const vector<Order>& orderList, const string& serviceType,
                     const string& cashier, int transactionNumber,
                     SalesSummary& sales) {
    clearScreen();
    cout << "================= CHECKOUT =================\n\n";
    displayOrder(orderList, serviceType);

    int subtotal = calculateSubtotal(orderList);
    string discountLabel;
    cout << "\n";
    int discount = askDiscount(subtotal, discountLabel);
    int total = subtotal - discount;

    PaymentInfo payment;
    while (true) {
        cout << "\n----------------------------------------\n";
        cout << "SUBTOTAL: " << moneyText(subtotal) << "\n";
        if (discount > 0) cout << "DISCOUNT: -" << moneyText(discount) << "\n";
        cout << "TOTAL TO PAY: " << moneyText(total) << "\n";
        cout << "----------------------------------------\n";
        cout << "SELECT PAYMENT METHOD\n";
        cout << "[1] CASH\n[2] CREDIT / DEBIT CARD\n[3] E-WALLET (GCASH / MAYA)\n";
        cout << "[0] BACK TO ORDER\n\n";

        int choice;
        if (!readInteger("Select payment method: ", choice) || choice > 3) {
            cout << "\nInvalid choice. Please select 0, 1, 2, or 3.\n";
            continue;
        }

        bool paid = false;
        if (choice == 0) return false;
        if (choice == 1) paid = payByCash(total, payment);
        if (choice == 2) paid = payByCard(total, transactionNumber, payment);
        if (choice == 3) paid = payByEWallet(total, payment);

        if (paid) break;
    }

    // Record the completed sale.
    sales.transactions++;
    sales.servingsSold += countServings(orderList);
    sales.gross += subtotal;
    sales.discounts += discount;
    sales.net += total;
    if (payment.method == "CASH") sales.cash += total;
    else if (payment.method == "CREDIT CARD" || payment.method == "DEBIT CARD") sales.card += total;
    else sales.ewallet += total;

    printReceipt(orderList, serviceType, cashier, transactionNumber,
                 subtotal, discount, discountLabel, total, payment);
    return true;
}

// -----------------------------
// TRANSACTION MENU
// -----------------------------

string chooseServiceType() {
    while (true) {
        cout << "SERVICE TYPE\n[1] DINE-IN\n[2] TAKE-OUT\n[0] BACK TO MAIN MENU\n\n";
        int choice;
        if (readInteger("Select service type: ", choice) && choice <= 2) {
            if (choice == 1) return "DINE-IN";
            if (choice == 2) return "TAKE-OUT";
            return "";
        }
        cout << "\nInvalid choice. Please select 0, 1, or 2.\n\n";
    }
}

void newTransaction(vector<Product>& catalog, int& transactionNumber,
                    const string& cashier, SalesSummary& sales) {
    clearScreen();
    cout << "===============================================\n";
    cout << "          MANG DELFIN SIOMAI HOUSE\n";
    cout << "                NEW TRANSACTION\n";
    cout << "===============================================\n\n";

    string serviceType = chooseServiceType();
    if (serviceType.empty()) return;

    vector<Order> orderList;

    while (true) {
        clearScreen();
        cout << "===============================================\n";
        cout << "          MANG DELFIN SIOMAI HOUSE\n";
        cout << "   TRANSACTION NO. " << zeroPad(transactionNumber, 4)
             << "  |  CASHIER: " << cashier << "\n";
        cout << "===============================================\n\n";

        displayOrder(orderList, serviceType);

        cout << "\n[1] ADD ITEM TO ORDER\n";
        cout << "[2] REMOVE ITEM FROM ORDER\n";
        cout << "[3] CHECKOUT AND PAYMENT\n";
        cout << "[4] CANCEL ORDER\n";
        cout << "[0] RETURN TO MAIN MENU\n\n";

        int choice;
        if (!readInteger("Select an option: ", choice)) {
            cout << "\nInvalid input. Please enter a number from 0 to 4.\n";
            pauseScreen();
            continue;
        }

        switch (choice) {
            case 1:
                addItemToOrder(orderList, catalog);
                break;

            case 2:
                removeItemFromOrder(orderList, catalog, serviceType);
                break;

            case 3:
                if (orderList.empty()) {
                    cout << "\nCannot checkout. No items have been ordered yet.\n";
                    pauseScreen();
                    break;
                }
                if (processCheckout(orderList, serviceType, cashier, transactionNumber, sales)) {
                    ++transactionNumber;
                    return; // Sale completed; sold servings stay deducted.
                }
                break;

            case 4:
                if (cancelOrder(orderList, catalog)) return;
                break;

            case 0:
                if (orderList.empty()) return;
                cout << "\nThe customer still has items in the order.\n";
                if (readYesNo("Return to main menu and cancel this order? (Y/N): ")) {
                    restoreStock(orderList, catalog);
                    return;
                }
                break;

            default:
                cout << "\nInvalid option. Please select a number from 0 to 4.\n";
                pauseScreen();
                break;
        }
    }
}

// -----------------------------
// SALES SUMMARY
// -----------------------------

void displaySalesSummary(const SalesSummary& sales, const string& cashier) {
    cout << "===============================================\n";
    cout << "          MANG DELFIN SIOMAI HOUSE\n";
    cout << "                SALES SUMMARY\n";
    cout << "===============================================\n";
    cout << "Cashier            : " << cashier << "\n";
    cout << "Date/Time          : " << currentDateTime() << "\n";
    cout << "-----------------------------------------------\n";
    cout << left << setw(26) << "Completed transactions:" << sales.transactions << "\n";
    cout << left << setw(26) << "Servings sold:" << sales.servingsSold << "\n";
    cout << left << setw(26) << "Gross sales:" << moneyText(sales.gross) << "\n";
    cout << left << setw(26) << "Discounts given:" << moneyText(sales.discounts) << "\n";
    cout << left << setw(26) << "NET SALES:" << moneyText(sales.net) << "\n";
    cout << "-----------------------------------------------\n";
    cout << left << setw(26) << "Cash payments:" << moneyText(sales.cash) << "\n";
    cout << left << setw(26) << "Card payments:" << moneyText(sales.card) << "\n";
    cout << left << setw(26) << "E-wallet payments:" << moneyText(sales.ewallet) << "\n";
    cout << "===============================================\n";
}

// -----------------------------
// MAIN MENU
// -----------------------------

string askCashierName() {
    clearScreen();
    cout << "===============================================\n";
    cout << "          MANG DELFIN SIOMAI HOUSE\n";
    cout << "             POINT OF SALE SYSTEM\n";
    cout << "===============================================\n\n";

    while (true) {
        string name = readLine("Enter cashier name: ");
        bool valid = name.size() >= 2 && name.size() <= 25;
        for (char c : name) {
            if (!isalpha(static_cast<unsigned char>(c)) && c != ' ' && c != '.' && c != '-') valid = false;
        }
        if (valid) return name;
        cout << "Invalid name. Use 2 to 25 letters (spaces, periods, and dashes are allowed).\n";
    }
}

int main() {
    int transactionNumber = 1;
    SalesSummary sales;
    string cashier = askCashierName();
    bool running = true;

    while (running) {
        clearScreen();

        cout << "===============================================\n";
        cout << "          MANG DELFIN SIOMAI HOUSE\n";
        cout << "             POINT OF SALE SYSTEM\n";
        cout << "===============================================\n";
        cout << "Cashier: " << cashier << "\n\n";

        cout << "[1] NEW TRANSACTION\n";
        cout << "[2] VIEW MENU AND AVAILABLE SERVINGS\n";
        cout << "[3] VIEW SALES SUMMARY\n";
        cout << "[0] EXIT SYSTEM\n\n";

        int choice;
        if (!readInteger("Select an option: ", choice)) {
            cout << "\nInvalid input. Please enter a number from 0 to 3.\n";
            pauseScreen();
            continue;
        }

        switch (choice) {
            case 1:
                newTransaction(products, transactionNumber, cashier, sales);
                break;

            case 2:
                viewProducts(products);
                break;

            case 3:
                clearScreen();
                displaySalesSummary(sales, cashier);
                pauseScreen();
                break;

            case 0:
                running = false;
                break;

            default:
                cout << "\nInvalid option. Select 0, 1, 2, or 3.\n";
                pauseScreen();
                break;
        }
    }

    clearScreen();
    displaySalesSummary(sales, cashier);
    cout << "\n       THANK YOU FOR USING OUR POS SYSTEM!\n";
    cout << "===============================================\n";

    return 0;
}
