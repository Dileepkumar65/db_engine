#pragma once
#include "dbe/common.hpp"
#include "dbe/errors.hpp"
#include <array>
#include <memory>
#include <string>
namespace dbe {
struct PagerStats {
    std::uint64_t page_reads{0};
    std::uint64_t cache_hits{0};
    std::uint64_t cache_misses{0};
    std::uint64_t dirty_writes{0};
};
class Pager {
public:
    explicit Pager(const std::string& filename);
    ~Pager();
    Pager(const Pager&) = delete;
    Pager& operator=(const Pager&) = delete;
    Pager(Pager&& other) noexcept;
    Pager& operator=(Pager&& other) noexcept;
    std::uint8_t* get_page(std::uint32_t page_num);
    const std::uint8_t* get_page(std::uint32_t page_num) const;
    void mark_dirty(std::uint32_t page_num);
    void flush_page(std::uint32_t page_num);
    void flush_all();
    void close();
    std::uint32_t num_pages() const;
    std::uint32_t file_pages() const;
    const PagerStats& stats() const;
    std::string filename() const;
    bool is_open() const;
private:
    struct PageSlot {
        std::unique_ptr<std::uint8_t[]> bytes{};
        bool dirty{false};
        bool loaded{false};
    };
    int fd_{-1};
    std::string filename_;
    std::uint32_t file_length_{0};
    std::uint32_t num_pages_{0};
    mutable PagerStats stats_{};
    std::array<PageSlot, TABLE_MAX_PAGES> pages_{};
    void read_page_from_disk(std::uint32_t page_num, std::uint8_t* dest) const;
    void write_page_to_disk(std::uint32_t page_num, const std::uint8_t* src);
    void reset_from(Pager&& other) noexcept;
};
}
