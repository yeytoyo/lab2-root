#pragma once

#include <cstddef>
#include <mutex>
#include <vector>

namespace compositor {

// Стратегия блокировки строк изображения. Компоновщик не знает, какая именно стратегия
// используется (принцип подстановки Лисков): режим race — это просто «пустая» блокировка.
class RowLocker {
public:
    virtual ~RowLocker() = default;
    virtual void lock(std::size_t row) = 0;
    virtual void unlock(std::size_t row) noexcept = 0;
};

// Режим 2: примитивов синхронизации нет, потоки свободно пишут в общие пиксели.
class NoLocker final : public RowLocker {
public:
    void lock(std::size_t) override {}
    void unlock(std::size_t) noexcept override {}
};

// Режим 3: набор мьютексов; строка y защищена мьютексом y % stripes.
// stripes == 1 — одна глобальная блокировка (максимальная конкуренция за мьютекс),
// stripes >= height — отдельный мьютекс на каждую строку (минимальная конкуренция).
class StripedLocker final : public RowLocker {
public:
    explicit StripedLocker(std::size_t stripes);

    void lock(std::size_t row) override { mutexes_[row % mutexes_.size()].value.lock(); }
    void unlock(std::size_t row) noexcept override {
        mutexes_[row % mutexes_.size()].value.unlock();
    }
    std::size_t stripes() const { return mutexes_.size(); }

private:
    // Выравнивание по линии кэша: соседние мьютексы не должны делить одну линию (false sharing).
    struct alignas(64) PaddedMutex {
        std::mutex value;
    };
    std::vector<PaddedMutex> mutexes_;
};

// RAII-обёртка: блокировка строки снимается даже при исключении.
class RowGuard {
public:
    RowGuard(RowLocker& locker, std::size_t row) : locker_(locker), row_(row) { locker_.lock(row_); }
    ~RowGuard() { locker_.unlock(row_); }
    RowGuard(const RowGuard&) = delete;
    RowGuard& operator=(const RowGuard&) = delete;

private:
    RowLocker& locker_;
    std::size_t row_;
};

}  // namespace compositor
