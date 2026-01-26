#include <bits/stdc++.h>

struct Order
{
    uint64_t orderId;
    bool isBuy;
    double price;
    uint64_t quantity;
    uint64_t timestampNs;
};

struct PriceLevel
{
    double price;
    uint64_t totalQuantity;
};

struct PriceLevelInternal
{
    double price;
    std::list<Order *> orders;
    uint64_t totalQuantity = 0;

    void addOrder(Order *o)
    {
        orders.push_back(o);
        totalQuantity += o->quantity;
    }

    void removeOrder(Order *o)
    {
        orders.remove(o);
        totalQuantity -= o->quantity;
    }

    bool empty() const { return orders.empty(); }
};

struct PriceComparator
{
    static int64_t toKey(double price)
    {
        return static_cast<int64_t>(price * 100000000.0);
    }
};

struct DescComparator
{
    bool operator()(int64_t a, int64_t b) const
    {
        return a > b;
    }
};

template <typename T>
class MemoryPool
{
private:
    std::vector<T *> available_;
    std::vector<T *> allAllocated_;

public:
    template <typename... Args>
    T *acquire(Args &&...args)
    {
        T *obj;
        if (!available_.empty())
        {
            obj = available_.back();
            available_.pop_back();
            *obj = T(std::forward<Args>(args)...);
        }
        else
        {
            obj = new T(std::forward<Args>(args)...);
            allAllocated_.push_back(obj);
        }
        return obj;
    }

    void release(T *obj)
    {
        available_.push_back(obj);
    }

    ~MemoryPool()
    {
        for (auto *ptr : allAllocated_)
        {
            delete ptr;
        }
    }
};

class OrderBook
{
private:
    std::map<int64_t, PriceLevelInternal *, DescComparator> bids_;
    std::map<int64_t, PriceLevelInternal *> asks_;
    std::unordered_map<uint64_t, Order *> orderLookup_;

    MemoryPool<Order> orderPool_;
    MemoryPool<PriceLevelInternal> levelPool_;

    PriceLevelInternal *getOrCreateLevel(bool isBuy, int64_t key, double price)
    {
        if (isBuy)
        {
            auto it = bids_.find(key);
            if (it != bids_.end())
            {
                return it->second;
            }
            PriceLevelInternal *level = levelPool_.acquire();
            level->price = price;
            level->orders.clear();
            level->totalQuantity = 0;
            bids_[key] = level;
            return level;
        }
        else
        {
            auto it = asks_.find(key);
            if (it != asks_.end())
            {
                return it->second;
            }
            PriceLevelInternal *level = levelPool_.acquire();
            level->price = price;
            level->orders.clear();
            level->totalQuantity = 0;
            asks_[key] = level;
            return level;
        }
    }

    void removeLevelIfEmpty(bool isBuy, int64_t key)
    {
        if (isBuy)
        {
            auto it = bids_.find(key);
            if (it != bids_.end() && it->second->empty())
            {
                levelPool_.release(it->second);
                bids_.erase(it);
            }
        }
        else
        {
            auto it = asks_.find(key);
            if (it != asks_.end() && it->second->empty())
            {
                levelPool_.release(it->second);
                asks_.erase(it);
            }
        }
    }

public:
    OrderBook() = default;
    ~OrderBook() = default;

    void addOrder(const Order &order)
    {
        Order *o = orderPool_.acquire(order);
        orderLookup_[o->orderId] = o;

        int64_t key = PriceComparator::toKey(o->price);
        PriceLevelInternal *level = getOrCreateLevel(o->isBuy, key, o->price);
        level->addOrder(o);
    }

    bool cancelOrder(uint64_t orderId)
    {
        auto it = orderLookup_.find(orderId);
        if (it == orderLookup_.end())
        {
            return false;
        }

        Order *o = it->second;
        int64_t key = PriceComparator::toKey(o->price);

        if (o->isBuy)
        {
            auto pit = bids_.find(key);
            if (pit != bids_.end())
            {
                pit->second->removeOrder(o);
                removeLevelIfEmpty(true, key);
            }
        }
        else
        {
            auto pit = asks_.find(key);
            if (pit != asks_.end())
            {
                pit->second->removeOrder(o);
                removeLevelIfEmpty(false, key);
            }
        }

        orderLookup_.erase(it);
        orderPool_.release(o);
        return true;
    }

    bool amendOrder(uint64_t orderId, double newPrice, uint64_t newQuantity)
    {
        auto it = orderLookup_.find(orderId);
        if (it == orderLookup_.end())
        {
            return false;
        }

        Order *o = it->second;
        double oldPrice = o->price;
        int64_t oldKey = PriceComparator::toKey(oldPrice);
        int64_t newKey = PriceComparator::toKey(newPrice);

        if (oldKey != newKey)
        {
            bool isBuy = o->isBuy;
            uint64_t timestamp = o->timestampNs;

            cancelOrder(orderId);

            Order newOrder{orderId, isBuy, newPrice, newQuantity, timestamp};
            addOrder(newOrder);
        }
        else
        {
            if (o->isBuy)
            {
                auto pit = bids_.find(oldKey);
                if (pit != bids_.end())
                {
                    pit->second->totalQuantity -= o->quantity;
                    pit->second->totalQuantity += newQuantity;
                }
            }
            else
            {
                auto pit = asks_.find(oldKey);
                if (pit != asks_.end())
                {
                    pit->second->totalQuantity -= o->quantity;
                    pit->second->totalQuantity += newQuantity;
                }
            }

            o->quantity = newQuantity;
        }

        return true;
    }

    void getSnapshot(size_t depth, std::vector<PriceLevel> &bids, std::vector<PriceLevel> &asks) const
    {
        bids.clear();
        asks.clear();

        size_t count = 0;
        for (const auto &pair : bids_)
        {
            if (count >= depth)
                break;
            bids.push_back({pair.second->price, pair.second->totalQuantity});
            ++count;
        }

        count = 0;
        for (const auto &pair : asks_)
        {
            if (count >= depth)
                break;
            asks.push_back({pair.second->price, pair.second->totalQuantity});
            ++count;
        }
    }

    void printBook(size_t depth = 10) const
    {
        std::vector<PriceLevel> bids, asks;
        getSnapshot(depth, bids, asks);

        std::cout << "\n========== ORDER BOOK ==========\n";
        std::cout << std::fixed << std::setprecision(2);

        std::cout << "\nASKS (Sell Orders):\n";
        std::cout << "Price      | Quantity\n";
        std::cout << "-----------|---------\n";

        for (auto it = asks.rbegin(); it != asks.rend(); ++it)
        {
            std::cout << std::setw(10) << it->price << " | "
                      << std::setw(8) << it->totalQuantity << "\n";
        }

        std::cout << "\n---------- SPREAD ----------\n\n";

        std::cout << "BIDS (Buy Orders):\n";
        std::cout << "Price      | Quantity\n";
        std::cout << "-----------|---------\n";
        for (const auto &bid : bids)
        {
            std::cout << std::setw(10) << bid.price << " | "
                      << std::setw(8) << bid.totalQuantity << "\n";
        }

        std::cout << "================================\n\n";
    }
};

uint64_t getTimestampNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::high_resolution_clock::now().time_since_epoch())
        .count();
}

int main()
{
    OrderBook orderBook;

    orderBook.addOrder({1, true, 101.25, 10, getTimestampNs()});
    orderBook.addOrder({2, true, 100.50, 20, getTimestampNs()});
    orderBook.addOrder({3, true, 101.25, 15, getTimestampNs()});
    orderBook.addOrder({4, false, 102.00, 15, getTimestampNs()});
    orderBook.addOrder({5, false, 103.00, 5, getTimestampNs()});
    orderBook.addOrder({6, false, 102.00, 10, getTimestampNs()});

    std::cout << "Initial book:";
    orderBook.printBook(5);

    std::vector<PriceLevel> bids, asks;
    orderBook.getSnapshot(3, bids, asks);

    std::cout << "Snapshot (top 3 levels):\n";
    std::cout << "Bids: ";
    for (const auto &bidLevel : bids)
    {
        std::cout << bidLevel.price << "(" << bidLevel.totalQuantity << ") ";
    }
    std::cout << "\nAsks: ";
    for (const auto &askLevel : asks)
    {
        std::cout << askLevel.price << "(" << askLevel.totalQuantity << ") ";
    }
    std::cout << "\n\n";

    orderBook.cancelOrder(2);
    std::cout << "After canceling order 2:";
    orderBook.printBook(5);

    orderBook.amendOrder(4, 102.00, 25);
    std::cout << "After amending order 4 quantity to 25:";
    orderBook.printBook(5);

    orderBook.amendOrder(5, 104.50, 5);
    std::cout << "After amending order 5 price to 104.50:";
    orderBook.printBook(5);

    return 0;
}