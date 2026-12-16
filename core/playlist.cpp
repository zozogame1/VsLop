#include "playlist.h"
#include <algorithm>
#include <ctime>
#include <numeric>
#include <random>

Playlist::Playlist() : rng_seed_(static_cast<unsigned int>(std::time(nullptr))) {}

void Playlist::clear() {
    items_.clear();
    shuffle_order_.clear();
    shuffle_pos_ = 0;
    current_index_ = -1;
}

void Playlist::add_item(const std::string& path, const std::string& display_name) {
    items_.push_back({path, display_name});
    if (shuffle_) {
        size_t pin = (current_index_ >= 0) ? static_cast<size_t>(current_index_) : 0;
        rebuild_shuffle_order(pin);
    }
}

const PlaylistItem* Playlist::current_item() const {
    if (current_index_ < 0 || static_cast<size_t>(current_index_) >= items_.size()) return nullptr;
    return &items_[static_cast<size_t>(current_index_)];
}

void Playlist::rebuild_shuffle_order(size_t pin_first_index) {
    shuffle_order_.resize(items_.size());
    std::iota(shuffle_order_.begin(), shuffle_order_.end(), 0);
    if (shuffle_order_.size() <= 1) {
        shuffle_pos_ = 0;
        return;
    }
    if (pin_first_index < shuffle_order_.size()) {
        std::swap(shuffle_order_[0], shuffle_order_[pin_first_index]);
    }
    std::mt19937 gen(++rng_seed_);
    std::shuffle(shuffle_order_.begin() + 1, shuffle_order_.end(), gen);
    shuffle_pos_ = 0;
}

void Playlist::set_shuffle(bool enabled) {
    if (shuffle_ == enabled) return;
    shuffle_ = enabled;
    if (shuffle_ && !items_.empty()) {
        size_t pin = (current_index_ >= 0) ? static_cast<size_t>(current_index_) : 0;
        rebuild_shuffle_order(pin);
    }
}

RepeatMode Playlist::cycle_repeat() {
    if (repeat_ == RepeatMode::None) repeat_ = RepeatMode::All;
    else if (repeat_ == RepeatMode::All) repeat_ = RepeatMode::One;
    else repeat_ = RepeatMode::None;
    return repeat_;
}

bool Playlist::select(size_t index) {
    if (index >= items_.size()) return false;
    current_index_ = static_cast<int>(index);
    if (shuffle_) {
        auto it = std::find(shuffle_order_.begin(), shuffle_order_.end(), index);
        if (it != shuffle_order_.end()) {
            shuffle_pos_ = static_cast<size_t>(it - shuffle_order_.begin());
        } else {
            rebuild_shuffle_order(index);
        }
    }
    return true;
}

bool Playlist::next(bool auto_advance) {
    if (items_.empty()) return false;
    if (current_index_ < 0) return select(0);

    if (auto_advance && repeat_ == RepeatMode::One) {
        return true;
    }

    if (shuffle_) {
        if (shuffle_order_.size() != items_.size()) {
            rebuild_shuffle_order(static_cast<size_t>(current_index_));
        }
        if (shuffle_pos_ + 1 < shuffle_order_.size()) {
            ++shuffle_pos_;
            current_index_ = static_cast<int>(shuffle_order_[shuffle_pos_]);
            return true;
        }
        if (repeat_ == RepeatMode::All) {
            std::mt19937 gen(++rng_seed_);
            std::shuffle(shuffle_order_.begin(), shuffle_order_.end(), gen);
            shuffle_pos_ = 0;
            current_index_ = static_cast<int>(shuffle_order_[0]);
            return true;
        }
        return false;
    }

    if (static_cast<size_t>(current_index_ + 1) < items_.size()) {
        ++current_index_;
        return true;
    }
    if (repeat_ == RepeatMode::All) {
        current_index_ = 0;
        return true;
    }
    return false;
}

bool Playlist::previous() {
    if (items_.empty()) return false;
    if (current_index_ < 0) return select(0);

    if (shuffle_) {
        if (shuffle_order_.size() != items_.size()) {
            rebuild_shuffle_order(static_cast<size_t>(current_index_));
        }
        if (shuffle_pos_ > 0) {
            --shuffle_pos_;
            current_index_ = static_cast<int>(shuffle_order_[shuffle_pos_]);
            return true;
        }
        if (repeat_ == RepeatMode::All && !shuffle_order_.empty()) {
            shuffle_pos_ = shuffle_order_.size() - 1;
            current_index_ = static_cast<int>(shuffle_order_[shuffle_pos_]);
            return true;
        }
        return false;
    }

    if (current_index_ > 0) {
        --current_index_;
        return true;
    }
    if (repeat_ == RepeatMode::All) {
        current_index_ = static_cast<int>(items_.size() - 1);
        return true;
    }
    return false;
}