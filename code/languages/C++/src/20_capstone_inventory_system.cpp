// -----------------------------------------------------------------------------
// 20_capstone_inventory_system.cpp - Putting It All Together
//
// Concept: A small but realistic warehouse inventory system that combines the
//          whole course: strong types and operator overloading (Money),
//          classes with invariants (Product), enum class, string_view parsing
//          with std::from_chars, std::optional, a custom exception hierarchy,
//          runtime polymorphism (pricing policies owned by std::unique_ptr),
//          commands as std::variant + std::visit, the strong exception
//          guarantee (batch transactions), a thread-safe class (mutex +
//          scoped_lock) driven by std::jthread workers, concepts and ranges
//          for reporting, and std::format with a custom formatter.
// Use Case: This is the shape of real back-end code: parse untrusted input,
//          validate it into well-typed objects, apply business rules
//          atomically, stay correct under concurrency, and report results.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g -pthread src/20_capstone_inventory_system.cpp -o 20_capstone
// Run:     ./20_capstone
// -----------------------------------------------------------------------------

#include <algorithm>    // std::ranges::sort.
#include <array>        // std::array.
#include <charconv>     // std::from_chars.
#include <compare>      // operator<=>.
#include <concepts>     // std::convertible_to, std::same_as.
#include <cstdint>      // std::int64_t.
#include <format>       // std::format, std::formatter.
#include <functional>   // std::less, std::ranges::greater.
#include <iostream>     // std::cout.
#include <map>          // std::map.
#include <memory>       // std::unique_ptr, std::make_unique.
#include <mutex>        // std::mutex, std::scoped_lock.
#include <optional>     // std::optional.
#include <ranges>       // std::views::filter, std::ranges::range_value_t.
#include <span>         // std::span.
#include <stdexcept>    // std::runtime_error.
#include <string>       // std::string.
#include <string_view>  // std::string_view.
#include <thread>       // std::jthread.
#include <utility>      // std::move.
#include <variant>      // std::variant, std::visit.
#include <vector>       // std::vector.

// -----------------------------------------------------------------------------
// STEP 1: A STRONG TYPE FOR MONEY (lessons 02, 08, 11)
// Money is stored as integer cents (never floating point). Wrapping the int64
// in a class means the compiler rejects mistakes like adding a quantity to a
// price: only the operations that make sense exist.
// -----------------------------------------------------------------------------
class Money {
public:
    constexpr Money() = default;
    static constexpr Money cents(std::int64_t c) { Money m; m.cents_ = c; return m; }
    constexpr std::int64_t in_cents() const { return cents_; }

    constexpr Money& operator+=(Money other) { cents_ += other.cents_; return *this; }
    friend constexpr Money operator+(Money a, Money b) { return a += b; }
    friend constexpr Money operator*(Money m, std::int64_t times) { return cents(m.cents_ * times); }
    constexpr Money percent_off(int percent) const { return cents(cents_ * (100 - percent) / 100); }

    auto operator<=>(const Money&) const = default;   // Also gives ==, <, >... (lesson 11).

private:
    std::int64_t cents_ = 0;
};

// Inheriting from formatter<std::string> reuses its parse(), so width and
// alignment specs like {:>10} work for Money too (compare lesson 18).
template <>
struct std::formatter<Money> : std::formatter<std::string> {
    auto format(Money m, std::format_context& ctx) const
    {
        const auto c = m.in_cents();
        return std::formatter<std::string>::format(std::format("${}.{:02}", c / 100, c % 100), ctx);
    }
};

enum class Category { Hardware, Electronics, Garden };

constexpr std::string_view to_string(Category c)
{
    switch (c) {
        case Category::Hardware:    return "hardware";
        case Category::Electronics: return "electronics";
        case Category::Garden:      return "garden";
    }
    return "unknown";
}

std::optional<Category> parse_category(std::string_view text)
{
    for (Category c : {Category::Hardware, Category::Electronics, Category::Garden}) {
        if (to_string(c) == text) { return c; }
    }
    return std::nullopt;                              // Absence is a normal outcome (lesson 16).
}

// -----------------------------------------------------------------------------
// STEP 2: ERRORS AND THE PRODUCT CLASS (lessons 08, 16)
// Invariants: non-empty SKU and name, price >= 0, quantity >= 0. The
// constructor refuses to create an invalid Product, and every mutator keeps
// the invariant or throws WITHOUT changing anything (strong guarantee).
// -----------------------------------------------------------------------------
class InventoryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;          // Inherit the constructors.
};

class Product {
public:
    Product(std::string sku, std::string name, Category category, Money price, int quantity)
        : sku_{std::move(sku)}, name_{std::move(name)}, category_{category}, price_{price}, quantity_{quantity}
    {
        if (sku_.empty() || name_.empty()) { throw InventoryError{"a product needs a SKU and a name"}; }
        if (price_ < Money{}) { throw InventoryError{"negative price for " + sku_}; }
        if (quantity_ < 0) { throw InventoryError{"negative quantity for " + sku_}; }
    }

    const std::string& sku() const { return sku_; }
    const std::string& name() const { return name_; }
    Category category() const { return category_; }
    Money price() const { return price_; }
    int quantity() const { return quantity_; }
    Money stock_value() const { return price_ * quantity_; }

    void add_stock(int amount)
    {
        if (amount <= 0) { throw InventoryError{std::format("restock amount must be positive ({})", amount)}; }
        quantity_ += amount;
    }
    void remove_stock(int amount)
    {
        if (amount <= 0 || amount > quantity_) {
            throw InventoryError{std::format("cannot remove {} x {} (only {} in stock)", amount, sku_, quantity_)};
        }
        quantity_ -= amount;
    }
    void set_price(Money price)
    {
        if (price < Money{}) { throw InventoryError{"negative price for " + sku_}; }
        price_ = price;
    }

private:                                              // Rule of zero: no special members needed.
    std::string sku_;
    std::string name_;
    Category category_;
    Money price_;
    int quantity_;
};

// -----------------------------------------------------------------------------
// STEP 3: PARSING UNTRUSTED TEXT (lessons 06, 07, 16)
// string_view slices the input without copying; from_chars converts numbers
// without exceptions or allocations. Bad lines are reported, not fatal.
// -----------------------------------------------------------------------------
constexpr std::string_view kCatalogCsv =
    "sku,name,category,price_cents,quantity\n"
    "HW-001,Hammer,hardware,1299,40\n"
    "HW-002,Screwdriver set,hardware,2450,15\n"
    "EL-001,USB-C cable,electronics,899,120\n"
    "EL-002,Headphones,electronics,5999,8\n"
    "GD-001,Garden hose,garden,3499,5\n"
    "GD-002,Tomato seeds,garden,not-a-price,30\n"     // Broken on purpose: bad number.
    "XX-001,Mystery box,toys,100,1\n"                 // Broken on purpose: unknown category.
    "EL-003,Power bank,electronics,2999,-4\n"         // Broken on purpose: violates an invariant.
    "EL-004,Power bank,electronics,2999,25\n";

std::vector<std::string_view> split(std::string_view text, char delimiter)
{
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    for (std::size_t pos = text.find(delimiter); pos != std::string_view::npos; pos = text.find(delimiter, start)) {
        parts.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    if (start < text.size()) { parts.push_back(text.substr(start)); } // Last piece (no trailing delimiter).
    return parts;
}

template <std::integral T>                            // Concept-constrained helper (lesson 12).
std::optional<T> to_number(std::string_view text)
{
    T value{};
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) { return std::nullopt; }
    return value;
}

struct ParseReport {
    std::vector<Product> products;
    std::vector<std::string> errors;
};

ParseReport parse_catalog(std::string_view csv)
{
    ParseReport report;
    const auto lines = split(csv, '\n');
    for (std::size_t i = 1; i < lines.size(); ++i) {  // Line 0 is the header.
        const auto fields = split(lines[i], ',');
        const auto line_no = i + 1;
        if (fields.size() != 5) {
            report.errors.push_back(std::format("line {}: expected 5 fields, got {}", line_no, fields.size()));
            continue;
        }
        const auto category = parse_category(fields[2]);
        const auto price = to_number<std::int64_t>(fields[3]);
        const auto quantity = to_number<int>(fields[4]);
        if (!category) { report.errors.push_back(std::format("line {}: unknown category '{}'", line_no, fields[2])); continue; }
        if (!price)    { report.errors.push_back(std::format("line {}: bad price '{}'", line_no, fields[3])); continue; }
        if (!quantity) { report.errors.push_back(std::format("line {}: bad quantity '{}'", line_no, fields[4])); continue; }
        try {
            report.products.emplace_back(std::string{fields[0]}, std::string{fields[1]}, *category,
                                         Money::cents(*price), *quantity);
        } catch (const InventoryError& e) {           // The constructor enforces the invariants.
            report.errors.push_back(std::format("line {}: {}", line_no, e.what()));
        }
    }
    return report;
}

// -----------------------------------------------------------------------------
// STEP 4: PRICING POLICIES - RUNTIME POLYMORPHISM (lessons 10, 14)
// The inventory does not know which policy it uses; it owns "some policy"
// through a unique_ptr to the abstract base.
// -----------------------------------------------------------------------------
class PricingPolicy {
public:
    virtual ~PricingPolicy() = default;
    virtual Money charge(const Product& product, int quantity) const = 0;
    virtual std::string describe() const = 0;
};

class BulkDiscount final : public PricingPolicy {
public:
    BulkDiscount(int min_quantity, int percent) : min_quantity_{min_quantity}, percent_{percent} {}
    Money charge(const Product& product, int quantity) const override
    {
        const Money list = product.price() * quantity;
        return quantity >= min_quantity_ ? list.percent_off(percent_) : list;
    }
    std::string describe() const override
    {
        return std::format("{}% off orders of {}+ units", percent_, min_quantity_);
    }
private:
    int min_quantity_;
    int percent_;
};

// -----------------------------------------------------------------------------
// STEP 5: COMMANDS AS A VARIANT (lesson 18)
// -----------------------------------------------------------------------------
struct Restock { std::string sku; int quantity; };
struct Sell    { std::string sku; int quantity; };
struct Reprice { std::string sku; Money price; };
using Command = std::variant<Restock, Sell, Reprice>;

template <typename... Fs>
struct overloaded : Fs... { using Fs::operator()...; };

// -----------------------------------------------------------------------------
// STEP 6: THE INVENTORY - A THREAD-SAFE CLASS (lessons 09, 13, 16, 17)
// Every public member function locks the mutex, so any number of threads may
// call them concurrently. The map uses std::less<> (a "transparent"
// comparator) so we can look up by string_view without building a string.
// -----------------------------------------------------------------------------
class Inventory {
public:
    explicit Inventory(std::unique_ptr<PricingPolicy> pricing) : pricing_{std::move(pricing)} {}

    void add(Product product)                         // Sink parameter: moved in (lesson 13).
    {
        std::scoped_lock lock{mutex_};
        std::string key = product.sku();
        if (!products_.try_emplace(std::move(key), std::move(product)).second) {
            throw InventoryError{"duplicate SKU " + product.sku()}; // try_emplace did not move on failure.
        }
    }

    void restock(std::string_view sku, int amount)
    {
        std::scoped_lock lock{mutex_};
        lookup(products_, sku).add_stock(amount);
    }

    Money sell(std::string_view sku, int amount)
    {
        std::scoped_lock lock{mutex_};
        Product& product = lookup(products_, sku);
        const Money charged = pricing_->charge(product, amount); // Compute first (cannot change state)...
        product.remove_stock(amount);                             // ...then mutate (may throw, changes nothing).
        return charged;
    }

    // STRONG GUARANTEE: all commands apply, or none do (lesson 16).
    void apply_batch(std::span<const Command> commands)
    {
        std::scoped_lock lock{mutex_};
        ProductMap draft = products_;                 // Work on a copy...
        for (const Command& command : commands) {
            std::visit(overloaded{
                [&draft](const Restock& c) { lookup(draft, c.sku).add_stock(c.quantity); },
                [&draft](const Sell& c)    { lookup(draft, c.sku).remove_stock(c.quantity); },
                [&draft](const Reprice& c) { lookup(draft, c.sku).set_price(c.price); },
            }, command);
        }
        products_.swap(draft);                        // ...commit with a no-throw swap.
    }

    std::optional<Product> find(std::string_view sku) const   // Returns a COPY: safe after unlocking.
    {
        std::scoped_lock lock{mutex_};
        if (auto it = products_.find(sku); it != products_.end()) { return it->second; }
        return std::nullopt;
    }

    std::vector<Product> snapshot() const
    {
        std::scoped_lock lock{mutex_};
        std::vector<Product> copy;
        copy.reserve(products_.size());
        for (const auto& [sku, product] : products_) { copy.push_back(product); }
        return copy;
    }

    std::string pricing_description() const { return pricing_->describe(); }

private:
    using ProductMap = std::map<std::string, Product, std::less<>>;

    static Product& lookup(ProductMap& map, std::string_view sku)
    {
        if (auto it = map.find(sku); it != map.end()) { return it->second; }
        throw InventoryError{std::format("unknown SKU {}", sku)};
    }

    mutable std::mutex mutex_;                        // mutable: const readers lock it too.
    ProductMap products_;
    std::unique_ptr<PricingPolicy> pricing_;
};

// -----------------------------------------------------------------------------
// STEP 7: GENERIC REPORTING WITH CONCEPTS AND RANGES (lessons 12, 15)
// print_table accepts ANY input range whose elements look like products: a
// vector, a filtered view, a reversed view...
// -----------------------------------------------------------------------------
template <typename T>
concept ProductLike = requires(const T& p) {
    { p.sku() } -> std::convertible_to<std::string_view>;
    { p.name() } -> std::convertible_to<std::string_view>;
    { p.quantity() } -> std::convertible_to<int>;
    { p.stock_value() } -> std::same_as<Money>;
};

template <std::ranges::input_range R>
    requires ProductLike<std::ranges::range_value_t<R>>
void print_table(std::string_view title, R&& products)
{
    std::cout << std::format("  {}\n", title);
    std::cout << std::format("    {:<7} {:<16} {:<12} {:>8} {:>5} {:>10}\n",
                             "SKU", "Name", "Category", "Price", "Qty", "Value");
    for (const auto& p : products) {
        std::cout << std::format("    {:<7} {:<16} {:<12} {:>8} {:>5} {:>10}\n", p.sku(), p.name(),
                                 to_string(p.category()), p.price(), p.quantity(), p.stock_value());
    }
}

int main()
{
    std::cout << "=== 1. Parse the catalog (untrusted input) ===\n";
    ParseReport parsed = parse_catalog(kCatalogCsv);
    std::cout << std::format("  {} valid products, {} rejected lines:\n", parsed.products.size(), parsed.errors.size());
    for (const std::string& error : parsed.errors) { std::cout << "    - " << error << '\n'; }

    std::cout << "\n=== 2. Load into the inventory ===\n";
    Inventory inventory{std::make_unique<BulkDiscount>(10, 10)};
    for (Product& product : parsed.products) { inventory.add(std::move(product)); }
    try {
        inventory.add(Product{"HW-001", "Duplicate hammer", Category::Hardware, Money::cents(1), 1});
    } catch (const InventoryError& e) {
        std::cout << "  rejected: " << e.what() << '\n';
    }
    std::cout << "  pricing policy: " << inventory.pricing_description() << '\n';
    print_table("initial stock (sorted by SKU, as the std::map keeps it):", inventory.snapshot());

    std::cout << "\n=== 3. Four workers restock concurrently ===\n";
    {
        constexpr std::array<std::string_view, 3> skus{"HW-001", "EL-002", "GD-001"};
        std::vector<std::jthread> workers;
        for (int worker = 1; worker <= 4; ++worker) {
            workers.emplace_back([&inventory, &skus, worker] {
                for (int round = 0; round < 25; ++round) {
                    for (std::string_view sku : skus) { inventory.restock(sku, worker); } // Locks inside.
                }
            });
        }
    }                                                 // jthreads join here.
    for (std::string_view sku : {"HW-001", "EL-002", "GD-001"}) {
        if (const auto product = inventory.find(sku)) {
            std::cout << std::format("  {} now has {} units (+250 = 25 rounds x (1+2+3+4))\n", sku, product->quantity());
        }
    }

    std::cout << "\n=== 4. Sales through the pricing policy ===\n";
    const std::vector<Sell> orders{{"HW-001", 3}, {"EL-001", 12}, {"EL-002", 999}, {"NOPE-1", 1}};
    Money revenue;
    for (const Sell& order : orders) {
        try {
            const Money charged = inventory.sell(order.sku, order.quantity);
            revenue += charged;
            std::cout << std::format("  sold {:>3} x {:<7} for {:>9}\n", order.quantity, order.sku, charged);
        } catch (const InventoryError& e) {
            std::cout << std::format("  FAILED {:>3} x {}: {}\n", order.quantity, order.sku, e.what());
        }
    }
    std::cout << std::format("  revenue: {}\n", revenue);

    std::cout << "\n=== 5. Batch transactions (all-or-nothing) ===\n";
    const std::vector<Command> bad_batch{
        Restock{"HW-002", 5}, Reprice{"EL-001", Money::cents(799)}, Sell{"GD-001", 10'000}, // Last one fails.
    };
    try {
        inventory.apply_batch(bad_batch);
    } catch (const InventoryError& e) {
        std::cout << "  batch rolled back: " << e.what() << '\n';
    }
    std::cout << std::format("  HW-002 still has {} units, EL-001 still costs {}\n",
                             inventory.find("HW-002")->quantity(), inventory.find("EL-001")->price());
    const std::vector<Command> good_batch{
        Restock{"HW-002", 5}, Reprice{"EL-001", Money::cents(799)}, Sell{"GD-001", 55},
    };
    inventory.apply_batch(good_batch);
    std::cout << std::format("  committed: HW-002 has {} units, EL-001 costs {}, GD-001 has {} units\n",
                             inventory.find("HW-002")->quantity(), inventory.find("EL-001")->price(),
                             inventory.find("GD-001")->quantity());

    std::cout << "\n=== 6. Reports ===\n";
    std::vector<Product> report = inventory.snapshot();
    std::ranges::sort(report, std::ranges::greater{}, &Product::stock_value); // Projection (lesson 15).
    print_table("by stock value, highest first:", report);
    print_table("low stock (< 30 units), a lazy filtered view:",
                report | std::views::filter([](const Product& p) { return p.quantity() < 30; }));

    std::map<Category, Money> per_category;
    for (const Product& p : report) { per_category[p.category()] += p.stock_value(); }
    Money total;
    std::cout << "  value per category:\n";
    for (const auto& [category, value] : per_category) {
        std::cout << std::format("    {:<12} {:>11}\n", to_string(category), value);
        total += value;
    }
    std::cout << std::format("    {:<12} {:>11}\n", "TOTAL", total);
    return 0;
}

// -----------------------------------------------------------------------------
// WHERE TO GO FROM HERE
//  - Split this file into headers and sources (money.hpp, product.hpp,
//    inventory.hpp/.cpp) and build it with CMake.
//  - Add unit tests (GoogleTest or Catch2) for Money, parsing and batches.
//  - Persist the inventory to a file or SQLite; read the CSV from disk.
//  - Profile the restock path with `perf`, then try a reader-writer lock
//    (std::shared_mutex) so concurrent find() calls do not block each other.
// -----------------------------------------------------------------------------
