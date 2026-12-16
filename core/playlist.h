#pragma once
#include <string>
#include <vector>
#include <cstddef>

struct PlaylistItem {
    std::string path;
    std::string display_name;
};

enum class RepeatMode {
    None = 0,
    All = 1,
    One = 2
};

class Playlist {
public:
    Playlist();

    void clear();
    void add_item(const std::string& path, const std::string& display_name);
    bool empty() const { return items_.empty(); }
    size_t size() const { return items_.size(); }
    const std::vector<PlaylistItem>& items() const { return items_; }

    int current_index() const { return current_index_; }
    const PlaylistItem* current_item() const;

    bool select(size_t index);
    bool next(bool auto_advance);
    bool previous();

    void set_shuffle(bool enabled);
    bool is_shuffle() const { return shuffle_; }

    void set_repeat(RepeatMode mode) { repeat_ = mode; }
    RepeatMode repeat_mode() const { return repeat_; }
    RepeatMode cycle_repeat();

private:
    void rebuild_shuffle_order(size_t pin_first_index);
    std::vector<PlaylistItem> items_;
    std::vector<size_t> shuffle_order_;
    size_t shuffle_pos_ = 0;
    int current_index_ = -1;
    bool shuffle_ = false;
    RepeatMode repeat_ = RepeatMode::None;
    unsigned int rng_seed_ = 0;
};