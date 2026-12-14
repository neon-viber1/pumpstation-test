#ifndef PUMP_BYTE_TRANSPORT_HPP
#define PUMP_BYTE_TRANSPORT_HPP

#include <cstddef>
#include <deque>
#include <span>
#include <vector>

namespace pump {

// Source of raw bytes (serial line, socket, ...).
class ByteTransport {
public:
    virtual ~ByteTransport() = default;

    // Reads up to buf.size() bytes. Returns the number of bytes stored in buf;
    // 0 means no data is available right now.
    virtual std::size_t read(std::span<std::byte> buf) = 0;
};

// In-memory transport for tests. Each pushed chunk is returned by read()
// without being merged with other chunks, so tests control read boundaries.
class FakeTransport final : public ByteTransport {
public:
    void push(std::span<const std::byte> chunk) {
        if (!chunk.empty()) chunks_.emplace_back(chunk.begin(), chunk.end());
    }

    std::size_t read(std::span<std::byte> buf) override {
        if (chunks_.empty() || buf.empty()) return 0;
        auto& front = chunks_.front();
        std::size_t n = front.size() - offset_;
        if (n > buf.size()) n = buf.size();
        for (std::size_t i = 0; i < n; ++i) buf[i] = front[offset_ + i];
        offset_ += n;
        if (offset_ == front.size()) {
            chunks_.pop_front();
            offset_ = 0;
        }
        return n;
    }

    bool empty() const { return chunks_.empty(); }

private:
    std::deque<std::vector<std::byte>> chunks_;
    std::size_t offset_ = 0;
};

}  // namespace pump

#endif
