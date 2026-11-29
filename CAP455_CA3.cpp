#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <algorithm>
using namespace std;

const string DATA_FILE = "products.dat";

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
    int type;          // 1 = regular, 2 = perishable
    int shelfLifeDays; // used only for perishable products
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
        : id(i), name(n), price(p), stock(s), sold(0), revenue(0) {
        validate();
    }
    virtual ~Product() {}

    int getId() const { return id; }
    void setId(int value) { id = value; }
    string getName() const { return name; }
    double getPrice() const { return price; }
    int getStock() const { return stock; }
    int getSold() const { return sold; }
    double getRevenue() const { return revenue; }

    void validate() const {
        if (id <= 0) throw ProductError("Product ID must be positive.");
        if (name.empty()) throw ProductError("Product name cannot be empty.");
        if (price < 0) throw ProductError("Price cannot be negative.");
        if (stock < 0) throw ProductError("Stock cannot be negative.");
    }
    void setPrice(double p) {
        if (p < 0) throw ProductError("Price cannot be negative.");
        price = p;
    }
    void addStock(int quantity) {
        if (quantity <= 0) throw ProductError("Quantity must be greater than zero.");
        *this += quantity;
    }
    bool recordSale(int quantity) {
        if (quantity <= 0) throw ProductError("Sale quantity must be greater than zero.");
        if (quantity > stock) return false;
        stock -= quantity;
        sold += quantity;
        revenue += quantity * price;
        return true;
    }

    Product& operator+=(int quantity) {
        if (quantity <= 0) throw ProductError("Stock addition must be positive.");
        stock += quantity;
        return *this;
    }
    bool operator==(const Product& other) const { return id == other.id; }
    bool operator<(const Product& other) const { return price < other.price; }
    explicit operator double() const { return price; }

    virtual int typeCode() const = 0;
    virtual int extraValue() const = 0;
    virtual string category() const = 0;
    virtual void showExtra(ostream& out) const = 0;
    virtual void readExtra(istream& in) = 0;

    virtual void display(ostream& out) const {
        out << "\nID: " << id << " | Name: " << name
            << " | Category: " << category()
            << " | Price: Rs. " << fixed << setprecision(2) << price
            << " | Stock: " << stock << " | Sold: " << sold
            << " | Revenue: Rs. " << revenue;
        showExtra(out);
        out << '\n';
    }

    friend ostream& operator<<(ostream& out, const Product& product) {
        product.display(out);
        return out;
    }
    friend istream& operator>>(istream& in, Product& product) {
        cout << "Product name: ";
        in >> ws;
        getline(in, product.name);
        cout << "Price: "; in >> product.price;
        cout << "Opening stock: "; in >> product.stock;
        if (in) product.validate();
        product.readExtra(in);
        return in;
    }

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

class Vendor {
    vector<Product*> products;

    Product* makeProduct(const ProductRecord& r) {
        Product* p = nullptr;
        if (r.type == 2) p = new PerishableProduct(r.id, r.name, r.price, r.stock, r.shelfLifeDays);
        else p = new RegularProduct(r.id, r.name, r.price, r.stock);
        // Restore sales fields through the record loader below.
        p->loadCommon(r);
        return p;
    }
    int findIndex(int id) const {
        for (size_t i = 0; i < products.size(); ++i)
            if (products[i]->getId() == id) return static_cast<int>(i);
        return -1;
    }
public:
    Vendor() { loadProducts(); }
    ~Vendor() {
        for (Product* p : products) delete p;
    }
    Vendor(const Vendor&) = delete;
    Vendor& operator=(const Vendor&) = delete;

    template <typename T>
    void showTotal(const T& collection) const {
        cout << "Total products: " << collection.size() << '\n';
    }

    void loadProducts() {
        ifstream file(DATA_FILE, ios::binary);
        if (!file) return;
        ProductRecord r{};
        while (file.read(reinterpret_cast<char*>(&r), sizeof(r))) products.push_back(makeProduct(r));
    }
    void saveProducts() const {
        ofstream file(DATA_FILE, ios::binary | ios::trunc);
        if (!file) throw ProductError("Unable to open data file for saving.");
        for (const Product* p : products) {
            ProductRecord r = p->toRecord();
            file.write(reinterpret_cast<const char*>(&r), sizeof(r));
        }
        if (!file) throw ProductError("An error occurred while writing product data.");
    }
    void addProduct() {
        int type, newId;
        cout << "\n1. Regular product  2. Perishable product\nChoose type: "; cin >> type;
        cout << "Product ID: "; cin >> newId;
        if (!cin || newId <= 0 || findIndex(newId) != -1) throw ProductError("Invalid or duplicate product ID.");
        Product* p = nullptr;
        if (type == 1) p = new RegularProduct();
        else if (type == 2) p = new PerishableProduct();
        else throw ProductError("Invalid product type.");
        try {
            // Input operator reads the common fields and the derived-class field.
            p->setId(newId);
            cin >> *p;
            if (!cin) throw ProductError("Invalid input. Please enter the values again.");
            products.push_back(p);
            saveProducts();
            cout << "Product added successfully.\n";
        } catch (...) { delete p; throw; }
    }
    void displayProducts() const {
        if (products.empty()) { cout << "No products available.\n"; return; }
        for (const Product* p : products) cout << *p;
        showTotal(products);
    }
    void searchProduct() const {
        int id; cout << "Enter product ID: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) cout << "Product not found.\n";
        else cout << *products[index];
    }
    void updateProduct() {
        int id; cout << "Enter product ID to update: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        Product* p = products[index];
        double newPrice; cout << "New price: "; cin >> newPrice; p->setPrice(newPrice);
        cout << "Updated price successfully.\n";
        saveProducts();
    }
    void addStock() {
        int id, quantity; cout << "Product ID: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << "Quantity to add: "; cin >> quantity;
        products[index]->addStock(quantity);
        saveProducts(); cout << "Stock updated successfully.\n";
    }
    void recordSale() {
        int id, quantity; cout << "Product ID: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << "Quantity sold: "; cin >> quantity;
        if (!products[index]->recordSale(quantity)) { cout << "Insufficient stock. Sale not recorded.\n"; return; }
        saveProducts(); cout << "Sale recorded successfully.\n";
    }
    void deleteProduct() {
        int id; cout << "Enter product ID to delete: "; cin >> id;
        int index = findIndex(id);
        if (index == -1) { cout << "Product not found.\n"; return; }
        cout << *products[index] << "Confirm deletion? (y/n): ";
        char choice; cin >> choice;
        if (choice != 'y' && choice != 'Y') { cout << "Deletion cancelled.\n"; return; }
        delete products[index];
        products.erase(products.begin() + index);
        saveProducts(); cout << "Product deleted successfully.\n";
    }
    void compareProducts() const {
        int first, second; cout << "Enter two product IDs: "; cin >> first >> second;
        int a = findIndex(first), b = findIndex(second);
        if (a == -1 || b == -1) { cout << "Both product IDs must exist.\n"; return; }
        const Product& p1 = *products[a]; const Product& p2 = *products[b];
        cout << (p1 == p2 ? "Same product ID.\n" : "Different products.\n");
        cout << (p1 < p2 ? "First product is cheaper.\n" : "First product is not cheaper.\n");
        double convertedPrice = static_cast<double>(p1);
        cout << "Price using type conversion: Rs. " << convertedPrice << '\n';
    }
    void salesReport() const {
        double total = 0;
        cout << "\n----------- SALES REPORT -----------\n";
        for (const Product* p : products) {
            cout << p->getName() << " | Sold: " << p->getSold()
                 << " | Revenue: Rs. " << fixed << setprecision(2) << p->getRevenue() << '\n';
            total += p->getRevenue();
        }
        cout << "Total revenue: Rs. " << total << '\n';
    }
};

int main() {
    try {
        Vendor vendor;
        int choice;
        do {
            cout << "\n===== STREET VENDOR DAILY SALES AND STOCK BOOK =====\n"
                 << "1. Add product\n2. Display products\n3. Search product\n"
                 << "4. Update product price\n5. Add stock\n6. Record sale\n"
                 << "7. Delete product\n8. Compare products\n9. Sales report\n0. Exit\n"
                 << "Enter choice: ";
            cin >> choice;
            if (!cin) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); cout << "Please enter a valid number.\n"; continue; }
            try {
                switch (choice) {
                    case 1: vendor.addProduct(); break;
                    case 2: vendor.displayProducts(); break;
                    case 3: vendor.searchProduct(); break;
                    case 4: vendor.updateProduct(); break;
                    case 5: vendor.addStock(); break;
                    case 6: vendor.recordSale(); break;
                    case 7: vendor.deleteProduct(); break;
                    case 8: vendor.compareProducts(); break;
                    case 9: vendor.salesReport(); break;
                    case 0: cout << "Data saved. Thank you!\n"; break;
                    default: cout << "Invalid menu choice.\n";
                }
            } catch (const ProductError& e) { cout << "Error: " << e.what() << '\n'; }
              catch (const exception& e) { cout << "Unexpected error: " << e.what() << '\n'; }
        } while (choice != 0);
    } catch (const exception& e) {
        cerr << "Application could not start: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
