#include <iostream>
#include <fstream>
#include <vector>
#include <list>
#include <string>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <algorithm>
#include <sstream>
#include <cstdio>
using namespace std;

const string DATA_FILE = "products.dat";
const string BACKUP_FILE = "products_backup.dat";
const string CSV_FILE = "products_export.csv";

class ProductError : public runtime_error {
public:
    explicit ProductError(const string& message) : runtime_error(message) {}
};


struct ProductRecord {
    int id;
    char name[60];
    double price;
    int stock;
    int sold;
    double revenue;
    int type;
    int shelfLifeDays;
};

class Product {
protected:
    int id;
    string name;
    double price;
    int stock;
    int sold;
    double revenue;
public:
    Product() : id(0), price(0), stock(0), sold(0), revenue(0) {}
    Product(int i, const string& n, double p, int s)
        : id(i), name(n), price(p), stock(s), sold(0), revenue(0) { validate(); }
    virtual ~Product() {}

    int getId() const { return id; }
    string getName() const { return name; }
    double getPrice() const { return price; }
    int getStock() const { return stock; }
    int getSold() const { return sold; }
    double getRevenue() const { return revenue; }

    void validate() const {
        if (id <= 0) throw ProductError("Product ID must be positive.");
        if (name.empty()) throw ProductError("Product name cannot be empty.");
        if (price < 0) throw ProductError("Price cannot be negative.");
        if (stock < 0 || sold < 0) throw ProductError("Quantity cannot be negative.");
    }
    void setPrice(double value) {
        if (value < 0) throw ProductError("Price cannot be negative.");
        price = value;
    }
    void addStock(int quantity) {
        if (quantity <= 0) throw ProductError("Quantity must be greater than zero.");
        stock += quantity;
    }
    bool recordSale(int quantity) {
        if (quantity <= 0) throw ProductError("Sale quantity must be greater than zero.");
        if (quantity > stock) return false;
        stock -= quantity;
        sold += quantity;
        revenue += quantity * price;
        return true;
    }

    virtual int typeCode() const = 0;
    virtual int extraValue() const = 0;
    virtual string category() const = 0;
    virtual void showExtra(ostream& out) const = 0;
    virtual void readExtra(istream& in) = 0;

    virtual void display(ostream& out) const {
        out << left << setw(7) << id << setw(22) << name << setw(14) << category()
            << right << setw(10) << fixed << setprecision(2) << price
            << setw(9) << stock << setw(8) << sold << setw(12) << revenue;
        showExtra(out);
        out << '\n';
    }

    friend ostream& operator<<(ostream& out, const Product& p) {
        p.display(out);
        return out;
    }
    friend istream& operator>>(istream& in, Product& p) {
        cout << "Product name: ";
        in >> ws;
        getline(in, p.name);
        cout << "Price: "; in >> p.price;
        cout << "Opening stock: "; in >> p.stock;
        if (in) p.validate();
        p.readExtra(in);
        return in;
    }
    bool operator==(const Product& other) const { return id == other.id; }
    bool operator<(const Product& other) const { return price < other.price; }
    explicit operator double() const { return price; }

    ProductRecord toRecord() const {
        ProductRecord r{};
        r.id = id;
        for (size_t i = 0; i < name.size() && i < sizeof(r.name) - 1; ++i) r.name[i] = name[i];
        r.price = price; r.stock = stock; r.sold = sold; r.revenue = revenue;
        r.type = typeCode(); r.shelfLifeDays = extraValue();
        return r;
    }
    void loadCommon(const ProductRecord& r) {
        id = r.id; name = r.name; price = r.price; stock = r.stock;
        sold = r.sold; revenue = r.revenue;
    }
};

class RegularProduct : public Product {
public:
    RegularProduct() : Product() {}
    RegularProduct(int i, const string& n, double p, int s) : Product(i, n, p, s) {}
    int typeCode() const override { return 1; }
    int extraValue() const override { return 0; }
    string category() const override { return "Regular"; }
    void showExtra(ostream&) const override {}
    void readExtra(istream&) override {}
};

class PerishableProduct : public Product {
    int shelfLifeDays;
public:
    PerishableProduct() : Product(), shelfLifeDays(1) {}
    PerishableProduct(int i, const string& n, double p, int s, int days)
        : Product(i, n, p, s), shelfLifeDays(days) {
        if (days <= 0) throw ProductError("Shelf life must be greater than zero.");
    }
    int typeCode() const override { return 2; }
    int extraValue() const override { return shelfLifeDays; }
    string category() const override { return "Perishable"; }
    void showExtra(ostream& out) const override { out << " | Shelf life: " << shelfLifeDays << " days"; }
    void readExtra(istream& in) override {
        cout << "Shelf life (days): "; in >> shelfLifeDays;
        if (in && shelfLifeDays <= 0) throw ProductError("Shelf life must be greater than zero.");
    }
};

// Function template used for collection summaries.
template <typename Collection>
void showCollectionSize(const Collection& items, const string& title) {
    cout << title << items.size() << '\n';
}

class Vendor {
    vector<Product*> products;
    list<int> recentChanges;
    vector<vector<ProductRecord>> undoStack;

    int findIndex(int id) const {
        auto it = find_if(products.begin(), products.end(), [id](const Product* p) {
            return p->getId() == id;
        });
        if (it == products.end()) return -1;
        return static_cast<int>(it - products.begin());
    }
    Product* makeProduct(const ProductRecord& r) {
        Product* p = nullptr;
        if (r.type == 2) p = new PerishableProduct(r.id, r.name, r.price, r.stock, r.shelfLifeDays);
        else p = new RegularProduct(r.id, r.name, r.price, r.stock);
        p->loadCommon(r);
        return p;
    }
    vector<ProductRecord> snapshot() const {
        vector<ProductRecord> data;
        for (const Product* p : products) data.push_back(p->toRecord());
        return data;
    }
    void remember() { undoStack.push_back(snapshot()); }
    void restoreSnapshot(const vector<ProductRecord>& data) {
        for (Product* p : products) delete p;
        products.clear();
        for (const ProductRecord& r : data) products.push_back(makeProduct(r));
        saveProducts();
    }
    void clearProducts() {
        for (Product* p : products) delete p;
        products.clear();
    }
public:
    Vendor() { loadProducts(); }
    ~Vendor() { clearProducts(); }
    Vendor(const Vendor&) = delete;
    Vendor& operator=(const Vendor&) = delete;

    void loadProducts() {
        ifstream file(DATA_FILE, ios::binary);
        if (!file) return;
        ProductRecord r{};
        while (file.read(reinterpret_cast<char*>(&r), sizeof(r))) products.push_back(makeProduct(r));
    }
    void saveProducts() const {
        ofstream file(DATA_FILE, ios::binary | ios::trunc);
        if (!file) throw ProductError("Unable to open product file for saving.");
        for (const Product* p : products) {
            ProductRecord r = p->toRecord();
            file.write(reinterpret_cast<const char*>(&r), sizeof(r));
        }
        if (!file) throw ProductError("Error while writing product data.");
    }
    void addProduct() {
        int type, id;
        cout << "\n1. Regular product  2. Perishable product\nChoose type: "; cin >> type;
        cout << "Product ID: "; cin >> id;
        if (!cin || id <= 0 || findIndex(id) != -1) throw ProductError("Invalid or duplicate product ID.");
        Product* p = nullptr;
        if (type == 1) p = new RegularProduct();
        else if (type == 2) p = new PerishableProduct();
        else throw ProductError("Invalid product type.");
        // ID is assigned through the input record after construction.
        try {
            // The constructor with common fields is used after reading details.
            string name; double price; int stock;
            cout << "Product name: "; cin >> ws; getline(cin, name);
            cout << "Price: "; cin >> price;
            cout << "Opening stock: "; cin >> stock;
            if (!cin || name.empty() || price < 0 || stock < 0) throw ProductError("Invalid product details.");
            delete p;
            if (type == 1) p = new RegularProduct(id, name, price, stock);
            else {
                int days; cout << "Shelf life (days): "; cin >> days;
                p = new PerishableProduct(id, name, price, stock, days);
            }
            remember(); products.push_back(p); saveProducts(); recentChanges.push_back(id);
            cout << "Product added successfully.\n";
        } catch (...) { delete p; throw; }
    }
    void displayProducts() const {
        if (products.empty()) { cout << "No products available.\n"; return; }
        cout << "\n" << left << setw(7) << "ID" << setw(22) << "Name" << setw(14) << "Category"
             << right << setw(10) << "Price" << setw(9) << "Stock" << setw(8) << "Sold" << setw(12) << "Revenue" << '\n';
        for (const Product* p : products) cout << *p;
        showCollectionSize(products, "Total products: ");
    }
    void searchProduct() const {
        int id; cout << "Product ID to search: "; cin >> id;
        auto it = find_if(products.begin(), products.end(), [id](const Product* p) { return p->getId() == id; });
        if (it == products.end()) cout << "Product not found.\n";
        else cout << **it;
    }
    void updateProduct() {
        int id; cout << "Product ID to update: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        double price; cout << "New price: "; cin >> price;
        if (!cin) throw ProductError("Invalid price input.");
        remember(); products[index]->setPrice(price); saveProducts(); recentChanges.push_back(id);
        cout << "Product updated successfully.\n";
    }
    void deleteProduct() {
        int id; cout << "Product ID to delete: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << *products[index] << "Confirm deletion? (y/n): ";
        char answer; cin >> answer;
        if (answer != 'y' && answer != 'Y') { cout << "Deletion cancelled.\n"; return; }
        remember(); delete products[index]; products.erase(products.begin() + index);
        saveProducts(); recentChanges.push_back(id); cout << "Product deleted.\n";
    }
    void addStock() {
        int id, quantity; cout << "Product ID: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << "Quantity to add: "; cin >> quantity;
        if (!cin || quantity <= 0) throw ProductError("Enter a positive quantity.");
        remember(); products[index]->addStock(quantity); saveProducts(); recentChanges.push_back(id);
        cout << "Stock updated.\n";
    }
    void recordSale() {
        int id, quantity; cout << "Product ID: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << "Quantity sold: "; cin >> quantity;
        if (!cin || quantity <= 0) throw ProductError("Enter a positive sale quantity.");
        if (quantity > products[index]->getStock()) { cout << "Insufficient stock. Sale not recorded.\n"; return; }
        remember(); products[index]->recordSale(quantity); saveProducts(); recentChanges.push_back(id);
        cout << "Sale recorded.\n";
    }
    void sortByPrice() {
        sort(products.begin(), products.end(), [](const Product* a, const Product* b) { return *a < *b; });
        cout << "Products sorted by price.\n";
    }
    void filterLowStock() const {
        int limit; cout << "Show products with stock at or below: "; cin >> limit;
        if (!cin || limit < 0) throw ProductError("Stock limit cannot be negative.");
        list<const Product*> lowStock;
        copy_if(products.begin(), products.end(), back_inserter(lowStock), [limit](const Product* p) { return p->getStock() <= limit; });
        cout << "\nLow stock products:\n";
        for (const Product* p : lowStock) cout << *p;
        showCollectionSize(lowStock, "Matching products: ");
    }
    void countPerishable() const {
        int total = count_if(products.begin(), products.end(), [](const Product* p) { return p->typeCode() == 2; });
        cout << "Perishable products: " << total << '\n';
    }
    void salesReport() const {
        double total = 0;
        cout << "\nSALES REPORT\n";
        for (const Product* p : products) {
            cout << p->getName() << " | Sold: " << p->getSold() << " | Revenue: Rs. " << p->getRevenue() << '\n';
            total += p->getRevenue();
        }
        cout << "Total revenue: Rs. " << fixed << setprecision(2) << total << '\n';
    }
    void backupData() const {
        ifstream source(DATA_FILE, ios::binary);
        if (!source) throw ProductError("No data file available to back up.");
        ofstream backup(BACKUP_FILE, ios::binary | ios::trunc);
        if (!backup) throw ProductError("Unable to create backup file.");
        backup << source.rdbuf();
        if (!backup) throw ProductError("Backup could not be completed.");
        cout << "Backup created: " << BACKUP_FILE << '\n';
    }
    void restoreBackup() {
        ifstream backup(BACKUP_FILE, ios::binary);
        if (!backup) throw ProductError("Backup file not found.");
        vector<ProductRecord> data;
        ProductRecord r{};
        while (backup.read(reinterpret_cast<char*>(&r), sizeof(r))) data.push_back(r);
        if (!backup.eof()) throw ProductError("Backup file could not be read.");
        remember(); restoreSnapshot(data);
        cout << "Backup restored successfully.\n";
    }
    void exportCSV() const {
        ofstream file(CSV_FILE);
        if (!file) throw ProductError("Unable to create CSV file.");
        file << "ID,Name,Category,Price,Stock,Sold,Revenue,Extra\n";
        for (const Product* p : products) {
            string safeName = p->getName();
            replace(safeName.begin(), safeName.end(), ',', ' ');
            file << p->getId() << ',' << '"' << safeName << "\","
                 << p->category() << ',' << p->getPrice() << ',' << p->getStock() << ','
                 << p->getSold() << ',' << p->getRevenue() << ',' << p->extraValue() << '\n';
        }
        cout << "CSV exported: " << CSV_FILE << '\n';
    }
    void undoLastChange() {
        if (undoStack.empty()) { cout << "Nothing to undo.\n"; return; }
        vector<ProductRecord> previous = undoStack.back();
        undoStack.pop_back();
        restoreSnapshot(previous);
        cout << "Last change undone.\n";
    }
};

int main() {
    try {
        Vendor vendor;
        int choice = -1;
        do {
            cout << "\n===== STREET VENDOR DAILY SALES AND STOCK BOOK - CA4 =====\n"
                 << "1. Add product\n2. Display all products\n3. Search product\n"
                 << "4. Update product price\n5. Delete product\n6. Add stock\n"
                 << "7. Record sale\n8. Sort products by price\n9. Find low stock products\n"
                 << "10. Count perishable products\n11. Sales report\n12. Create backup\n"
                 << "13. Restore backup\n14. Export CSV\n15. Undo last change\n0. Exit\nChoice: ";
            cin >> choice;
            if (!cin) {
                cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n');
                cout << "Please enter a valid menu number.\n"; continue;
            }
            try {
                switch (choice) {
                    case 1: vendor.addProduct(); break;
                    case 2: vendor.displayProducts(); break;
                    case 3: vendor.searchProduct(); break;
                    case 4: vendor.updateProduct(); break;
                    case 5: vendor.deleteProduct(); break;
                    case 6: vendor.addStock(); break;
                    case 7: vendor.recordSale(); break;
                    case 8: vendor.sortByPrice(); break;
                    case 9: vendor.filterLowStock(); break;
                    case 10: vendor.countPerishable(); break;
                    case 11: vendor.salesReport(); break;
                    case 12: vendor.backupData(); break;
                    case 13: vendor.restoreBackup(); break;
                    case 14: vendor.exportCSV(); break;
                    case 15: vendor.undoLastChange(); break;
                    case 0: cout << "Thank you. Data is saved.\n"; break;
                    default: cout << "Invalid menu choice.\n";
                }
            } catch (const ProductError& e) {
                cout << "Error: " << e.what() << '\n';
            } catch (const exception& e) {
                cout << "Unexpected error: " << e.what() << '\n';
            }
        } while (choice != 0);
    } catch (const exception& e) {
        cerr << "Application could not start: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
