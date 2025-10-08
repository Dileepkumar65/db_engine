#include "dbe/pager.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <sstream>
#include <vector>
namespace dbe {
static std::string errno_msg(const std::string& prefix) { return prefix + ": " + std::strerror(errno); }
Pager::Pager(const std::string& filename) : filename_(filename) {
    fd_ = ::open(filename.c_str(), O_RDWR | O_CREAT, S_IWUSR | S_IRUSR);
    if (fd_ == -1) throw IoError(errno_msg("unable to open database file"));
    off_t len = ::lseek(fd_, 0, SEEK_END);
    if (len < 0) throw IoError(errno_msg("unable to seek database file"));
    file_length_ = static_cast<std::uint32_t>(len);
    if (file_length_ % PAGE_SIZE != 0) throw IoError("database file is not a whole number of pages");
    num_pages_ = file_length_ / PAGE_SIZE;
}
Pager::~Pager() { try { close(); } catch (...) {} }
Pager::Pager(Pager&& other) noexcept { reset_from(std::move(other)); }
Pager& Pager::operator=(Pager&& other) noexcept {
    if (this != &other) { try { close(); } catch (...) {} reset_from(std::move(other)); }
    return *this;
}
void Pager::reset_from(Pager&& other) noexcept {
    fd_ = other.fd_; other.fd_ = -1;
    filename_ = std::move(other.filename_);
    file_length_ = other.file_length_; other.file_length_ = 0;
    num_pages_ = other.num_pages_; other.num_pages_ = 0;
    stats_ = other.stats_;
    for (std::size_t i = 0; i < TABLE_MAX_PAGES; ++i) pages_[i] = std::move(other.pages_[i]);
}
std::uint8_t* Pager::get_page(std::uint32_t page_num) {
    if (page_num >= TABLE_MAX_PAGES) throw RuntimeError("page number out of bounds");
    auto& slot = pages_[page_num];
    if (slot.bytes) {
        stats_.cache_hits++;
        return slot.bytes.get();
    }
    stats_.cache_misses++;
    slot.bytes.reset(new std::uint8_t[PAGE_SIZE]);
    std::memset(slot.bytes.get(), 0, PAGE_SIZE);
    std::uint32_t pages_in_file = file_length_ / PAGE_SIZE;
    if (page_num < pages_in_file) read_page_from_disk(page_num, slot.bytes.get());
    slot.loaded = true;
    if (page_num >= num_pages_) num_pages_ = page_num + 1;
    return slot.bytes.get();
}
const std::uint8_t* Pager::get_page(std::uint32_t page_num) const { return const_cast<Pager*>(this)->get_page(page_num); }
void Pager::read_page_from_disk(std::uint32_t page_num, std::uint8_t* dest) const {
    off_t off = ::lseek(fd_, static_cast<off_t>(page_num) * static_cast<off_t>(PAGE_SIZE), SEEK_SET);
    if (off < 0) throw IoError(errno_msg("error seeking for read"));
    ssize_t n = ::read(fd_, dest, PAGE_SIZE);
    if (n < 0) throw IoError(errno_msg("error reading page"));
    if (n != static_cast<ssize_t>(PAGE_SIZE)) std::memset(dest + n, 0, PAGE_SIZE - static_cast<std::size_t>(n));
    stats_.page_reads++;
}
void Pager::write_page_to_disk(std::uint32_t page_num, const std::uint8_t* src) {
    off_t off = ::lseek(fd_, static_cast<off_t>(page_num) * static_cast<off_t>(PAGE_SIZE), SEEK_SET);
    if (off < 0) throw IoError(errno_msg("error seeking for write"));
    ssize_t n = ::write(fd_, src, PAGE_SIZE);
    if (n != static_cast<ssize_t>(PAGE_SIZE)) throw IoError(errno_msg("error writing page"));
    if (page_num >= file_length_ / PAGE_SIZE) file_length_ = (page_num + 1) * PAGE_SIZE;
    stats_.dirty_writes++;
}
void Pager::mark_dirty(std::uint32_t page_num) {
    if (page_num >= TABLE_MAX_PAGES || !pages_[page_num].bytes) throw RuntimeError("mark_dirty on unloaded page");
    pages_[page_num].dirty = true;
}
void Pager::flush_page(std::uint32_t page_num) {
    if (page_num >= TABLE_MAX_PAGES) throw RuntimeError("flush page out of range");
    auto& slot = pages_[page_num];
    if (!slot.bytes || !slot.dirty) return;
    write_page_to_disk(page_num, slot.bytes.get());
    slot.dirty = false;
}
void Pager::flush_all() { for (std::uint32_t i = 0; i < num_pages_; ++i) flush_page(i); }
void Pager::close() {
    if (fd_ == -1) return;
    flush_all();
    if (::close(fd_) == -1) throw IoError(errno_msg("error closing database file"));
    fd_ = -1;
    for (auto& p : pages_) p = PageSlot{};
}
std::uint32_t Pager::num_pages() const { return num_pages_; }
std::uint32_t Pager::file_pages() const { return file_length_ / PAGE_SIZE; }
const PagerStats& Pager::stats() const { return stats_; }
std::string Pager::filename() const { return filename_; }
bool Pager::is_open() const { return fd_ != -1; }
}
namespace dbe {
std::string pager_stats_debug_string(const PagerStats& st) {
    std::ostringstream os;
    os << "page_reads=";
    os << st.page_reads;
    os << " cache_hits=";
    os << st.cache_hits;
    os << " cache_misses=";
    os << st.cache_misses;
    os << " dirty_writes=";
    os << st.dirty_writes;
    return os.str();
}
bool pager_stats_have_activity(const PagerStats& st) {
    return st.page_reads != 0 || st.cache_hits != 0 || st.cache_misses != 0 || st.dirty_writes != 0;
}
double pager_cache_hit_ratio(const PagerStats& st) {
    const double total = static_cast<double>(st.cache_hits + st.cache_misses);
    if (total == 0.0) {
        return 0.0;
    }
    return static_cast<double>(st.cache_hits) / total;
}
std::vector<std::string> pager_stats_notes(const PagerStats& st) {
    std::vector<std::string> notes;
    if (!pager_stats_have_activity(st)) {
        notes.push_back("pager has not served pages yet");
    }
    if (st.cache_misses > st.cache_hits) {
        notes.push_back("cache misses exceed hits");
    }
    if (st.dirty_writes == 0) {
        notes.push_back("no dirty pages flushed");
    }
    return notes;
}
}
namespace dbe {
std::string pager_capacity_debug_string(std::uint32_t num_pages) {
    std::ostringstream os;
    os << "pages=";
    os << num_pages;
    os << " bytes=";
    os << static_cast<std::uint64_t>(num_pages) * PAGE_SIZE;
    os << " max_pages=";
    os << TABLE_MAX_PAGES;
    return os.str();
}
bool pager_page_number_is_valid(std::uint32_t page_num) {
    return page_num < TABLE_MAX_PAGES;
}
std::uint64_t pager_bytes_for_pages(std::uint32_t pages) {
    return static_cast<std::uint64_t>(pages) * static_cast<std::uint64_t>(PAGE_SIZE);
}
std::uint32_t pager_pages_for_bytes(std::uint64_t bytes) {
    std::uint64_t pages = bytes / PAGE_SIZE;
    if (bytes % PAGE_SIZE != 0) {
        ++pages;
    }
    if (pages > TABLE_MAX_PAGES) {
        return static_cast<std::uint32_t>(TABLE_MAX_PAGES);
    }
    return static_cast<std::uint32_t>(pages);
}
}
