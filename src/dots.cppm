// A screen of dots: two columns of four rows to a character (U+2800..U+28FF, one column wide in every
// terminal), and the animations and games that play on it. Whoever shows them says what happened since
// the last frame and gives the colours. Pure: it reads no clock, no terminal and no environment.
export module mcpplibs.cliui.dots;

import std;

export namespace mcpplibs::cliui::dots {

// In dots; `width` is even and `height` a multiple of four.
struct Size {
    int width { 48 }, height { 4 };
    bool operator==(const Size&) const = default;
};

// `Failed` is apart from `Red`, which a piece of the stack may have.
enum class Colour : std::uint8_t {
    None, Dark, Grey, Default, White, Cyan, BrightCyan, Magenta, Blue, Yellow, Red, Green, BrightGreen, Failed,
};

// The escape sequence a colour begins with.
using Paint = std::function<std::string(Colour)>;
[[nodiscard]] std::string sixteen(Colour c);   // the terminal's own palette

class Screen {
public:
    explicit Screen(Size size = {}) : size_(size), dots_(static_cast<std::size_t>(size.width * size.height)) {}

    [[nodiscard]] Size size() const { return size_; }
    // Lights the dot nearest (x, y); one off the screen is ignored.
    void set(double x, double y, Colour c);
    [[nodiscard]] Colour at(int x, int y) const { return dots_[static_cast<std::size_t>(y * size_.width + x)]; }

    // A line of text for each four rows of dots. A character has one colour: its brightest dot's, grey and
    // dark counting least. Without `paint` the shapes alone remain.
    [[nodiscard]] std::vector<std::string> lines(const Paint& paint = {}) const;

private:
    Size size_;
    std::vector<Colour> dots_;
};

// What happened since the last frame.
struct Input {
    double      dt       = 0.0;     // seconds
    std::size_t finished = 0;       // steps finished
    double      fraction = 0.0;     // of the whole, 0 to 1
    bool        failed   = false;
};

// An animation takes its tempo from the work: time moves it slowly, which shows that the program is alive;
// finished steps move it further, which shows that it is busy; a failure changes it. A wait looks like one.
// Given a seed and a sequence of inputs it draws the same frames.
class Animation {
public:
    virtual ~Animation() = default;
    virtual void update(const Input& in) = 0;
    // A part of the work begins that is shown in this colour.
    virtual void part(Colour) {}
    virtual void draw(Screen& screen) const = 0;
};

enum class Key { Up, Down, Left, Right, Space };

// An animation that is steered. It runs at a speed of its own: `update` reads the time only. A round that
// ends starts again at once, and the best one is kept.
class Game : public Animation {
public:
    virtual void key(Key k) = 0;
    [[nodiscard]] virtual int score() const = 0;
    [[nodiscard]] virtual int best() const = 0;
};

// chomp: a chomper stands at the fraction, the pellets ahead of it are the work left, a ghost follows.
// snake: eats a food in the colour of each part, and grows with the fraction.
// stack: Tetris on its side, its filled part the fraction.
// ions:  an emitter at the right builds the deposit at the left, which is the fraction.
[[nodiscard]] std::span<const std::string_view> names();
[[nodiscard]] std::unique_ptr<Animation> make(std::string_view name, std::uint64_t seed, Size size = {});   // null: no such name

// snake: the arrows. stack: up and down move, left drops, right or space turns. runner: space or up jumps.
[[nodiscard]] std::span<const std::string_view> game_names();
[[nodiscard]] std::unique_ptr<Game> make_game(std::string_view name, std::uint64_t seed, Size size = {});

}  // namespace mcpplibs::cliui::dots

module :private;

namespace mcpplibs::cliui::dots {

// Of this module alone.
using Rows = std::span<const std::string_view>;   // a picture: 'X' is lit

void sprite(Screen& screen, double x, double y, Rows rows, Colour c);
std::unique_ptr<Animation> make_chomp(Size size);
std::unique_ptr<Animation> make_snake(std::uint64_t seed, Size size);
std::unique_ptr<Animation> make_stack(std::uint64_t seed, Size size);
std::unique_ptr<Animation> make_ions(std::uint64_t seed, Size size);
std::unique_ptr<Game> make_snake_game(std::uint64_t seed, Size size);
std::unique_ptr<Game> make_stack_game(std::uint64_t seed, Size size);
std::unique_ptr<Game> make_runner_game(std::uint64_t seed, Size size);

// ─── screen ───────────────────────────────────────────────

namespace {

constexpr std::array<std::string_view, 4> kNames{"chomp", "snake", "stack", "ions"};
constexpr std::array<std::string_view, 3> kGames{"snake", "stack", "runner"};

// The bit of the dot at (column in the character, row in the line).
constexpr std::uint8_t kBit[2][4] = {{0x01, 0x02, 0x04, 0x40}, {0x08, 0x10, 0x20, 0x80}};

int rank_(Colour c) { return c == Colour::None ? -1 : c == Colour::Grey || c == Colour::Dark ? 0 : 1; }

void append_(std::string& out, std::uint8_t bits) {
    const char32_t code = 0x2800 + bits;
    out += static_cast<char>(0xE0 | (code >> 12));
    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (code & 0x3F));
}

}  // namespace

std::string sixteen(Colour c) {
    switch (c) {
        case Colour::Dark:        return "\x1b[2;90m";
        case Colour::Grey:        return "\x1b[90m";
        case Colour::Default:     return "\x1b[39m";
        case Colour::White:       return "\x1b[97m";
        case Colour::Cyan:        return "\x1b[36m";
        case Colour::BrightCyan:  return "\x1b[96m";
        case Colour::Magenta:     return "\x1b[95m";
        case Colour::Blue:        return "\x1b[94m";
        case Colour::Yellow:      return "\x1b[93m";
        case Colour::Failed:
        case Colour::Red:         return "\x1b[91m";
        case Colour::Green:       return "\x1b[32m";
        case Colour::BrightGreen: return "\x1b[92m";
        case Colour::None:        break;
    }
    return "\x1b[90m";
}

void Screen::set(double x, double y, Colour c) {
    const auto column = static_cast<int>(std::lround(x)), row = static_cast<int>(std::lround(y));
    if (column < 0 || column >= size_.width || row < 0 || row >= size_.height) return;
    dots_[static_cast<std::size_t>(row * size_.width + column)] = c;
}

std::vector<std::string> Screen::lines(const Paint& paint) const {
    std::vector<std::string> out;
    for (int top = 0; top < size_.height; top += 4) {
        std::string line;
        Colour open = Colour::None;
        for (int left = 0; left < size_.width; left += 2) {
            std::uint8_t bits = 0;
            Colour c = Colour::None;
            for (int dot = 0; dot < 8; ++dot) {
                const Colour d = at(left + dot / 4, top + dot % 4);
                if (d == Colour::None) continue;
                bits |= kBit[dot / 4][dot % 4];
                if (rank_(d) > rank_(c)) c = d;
            }
            if (paint && bits != 0 && c != open) {
                line += paint(c);
                open = c;
            }
            append_(line, bits);
        }
        if (open != Colour::None) line += "\x1b[0m";
        out.push_back(std::move(line));
    }
    return out;
}

void sprite(Screen& screen, double x, double y, Rows rows, Colour c) {
    for (std::size_t dy = 0; dy < rows.size(); ++dy)
        for (std::size_t dx = 0; dx < rows[dy].size(); ++dx)
            if (rows[dy][dx] == 'X') screen.set(x + static_cast<double>(dx), y + static_cast<double>(dy), c);
}

std::span<const std::string_view> names() { return kNames; }
std::span<const std::string_view> game_names() { return kGames; }

std::unique_ptr<Animation> make(std::string_view name, std::uint64_t seed, Size size) {
    if (name == "chomp") return make_chomp(size);
    if (name == "snake") return make_snake(seed, size);
    if (name == "stack") return make_stack(seed, size);
    if (name == "ions") return make_ions(seed, size);
    return nullptr;
}

std::unique_ptr<Game> make_game(std::string_view name, std::uint64_t seed, Size size) {
    if (name == "snake") return make_snake_game(seed, size);
    if (name == "stack") return make_stack_game(seed, size);
    if (name == "runner") return make_runner_game(seed, size);
    return nullptr;
}

// ─── chomp ───────────────────────────────────────────────

namespace {

// Drawn in four rows, and in seven where the screen has eight.
struct Look {
    int size, gap, pellet, every;   // of a figure; between the two; the pellets' row and spacing
    std::array<Rows, 2> ghost;
    std::array<Rows, 3> chomper;    // shut, half open, open
};

constexpr std::array<std::string_view, 4> kGhostA4{".XX.", "XXXX", "XXXX", "X.X."}, kGhostB4{".XX.", "XXXX", "XXXX", ".X.X"};
constexpr std::array<std::string_view, 4> kShut4{".XX.", "XXXX", "XXXX", ".XX."}, kOpen4{".XXX", "XX..", "XX..", ".XXX"};
constexpr std::array<std::string_view, 7> kGhostA7{"..XXX..", ".XXXXX.", "X..X..X", "X..X..X", "XXXXXXX", "XXXXXXX", "X.X.X.X"};
constexpr std::array<std::string_view, 7> kGhostB7{"..XXX..", ".XXXXX.", "X..X..X", "X..X..X", "XXXXXXX", "XXXXXXX", ".X.X.X."};
constexpr std::array<std::string_view, 7> kShut7{"..XXX..", ".XXXXX.", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX.."};
constexpr std::array<std::string_view, 7> kHalf7{"..XXX..", ".XXXXX.", "XXXXXXX", "XXXX...", "XXXXXXX", ".XXXXX.", "..XXX.."};
constexpr std::array<std::string_view, 7> kOpen7{"..XXX..", ".XXXXX.", "XXXXX..", "XXX....", "XXXXX..", ".XXXXX.", "..XXX.."};

Look drawn_for_(Size size) {
    if (size.height >= 8) return {7, 4, 3, 4, {kGhostA7, kGhostB7}, {kShut7, kHalf7, kOpen7}};
    return {4, 3, 2, 2, {kGhostA4, kGhostB4}, {kShut4, kOpen4, kOpen4}};
}

// The chomper's place is the fraction, the pellets ahead of it the work left; a ghost follows, and has
// caught it once something failed. It chomps as steps finish, and slowly without.
class Chomp final : public Animation {
public:
    explicit Chomp(Size size) : size_(size), look_(drawn_for_(size)) {}

    void update(const Input& in) override {
        t_ += in.dt;
        failed_ = in.failed;
        x_ = in.fraction * (size_.width - look_.size - 1);
        if (in.finished > 0) shut_ = !shut_;
        else if (static_cast<long>(t_ * 2) % 2) shut_ = false;
    }

    void draw(Screen& screen) const override {
        for (int x = static_cast<int>(x_) + look_.size + 1; x < size_.width; x += look_.every) screen.set(x, look_.pellet, Colour::Grey);
        const auto stride = static_cast<std::size_t>(t_ * 4) % 2;
        const double behind = failed_ ? look_.size - 1 : look_.size + look_.gap;
        sprite(screen, x_ - behind, 0, look_.ghost[stride], Colour::BrightCyan);
        const std::size_t mouth = shut_ || failed_ ? 0 : static_cast<long>(t_ * 10) % 2 ? 1 : 2;
        sprite(screen, x_, 0, look_.chomper[mouth], failed_ ? Colour::Failed : Colour::Yellow);
    }

private:
    Size size_;
    Look look_;
    double t_ = 0, x_ = 0;
    bool shut_ = false, failed_ = false;
};

}  // namespace

std::unique_ptr<Animation> make_chomp(Size size) { return std::make_unique<Chomp>(size); }

// ─── ions ───────────────────────────────────────────────

namespace {

// An emitter on the right edge scans the rows and fires as steps finish. What it fires flies left and ends
// at the deposit, whose area is the fraction exactly, each dot in the colour of the part that was begun last
// when it was laid. The ions show the pace, the deposit the progress.
class Ions final : public Animation {
public:
    Ions(std::uint64_t seed, Size size) : size_(size), middle_((size.height - 1) / 2.0), random_(seed), muzzle_(middle_) {}

    void part(Colour c) override { current_ = c; }

    void update(const Input& in) override {
        t_ += in.dt;
        failed_ = in.failed;
        const auto target = static_cast<std::size_t>(in.fraction * (size_.width - 4) * size_.height);
        while (deposit_.size() < target) deposit_.push_back(current_);
        muzzle_ = middle_ + middle_ * std::sin(t_ * 3);
        flash_ = std::max(0.0, flash_ - in.dt);
        if (in.finished > 0 && !failed_) fire_(std::min<std::size_t>(3, 1 + in.finished / 20));
        const auto front = static_cast<double>(deposit_.size() / static_cast<std::size_t>(size_.height));
        for (auto& ion : flying_) ion.x -= 2.5 * in.dt * 10;
        std::erase_if(flying_, [&](const Ion& ion) { return ion.x <= front + 1; });
    }

    void draw(Screen& screen) const override {
        const int rows = size_.height, right = size_.width - 1;
        for (std::size_t i = 0; i < deposit_.size(); ++i) {
            const bool breach = failed_ && i + static_cast<std::size_t>(rows) >= deposit_.size();
            screen.set(static_cast<double>(i / static_cast<std::size_t>(rows)), rows - 1 - static_cast<int>(i % static_cast<std::size_t>(rows)),
                       breach ? Colour::Failed : deposit_[i]);
        }
        for (const auto& ion : flying_) screen.set(ion.x, std::clamp(ion.y, 0.0, rows - 1.0), ion.colour);
        for (int y = 0; y < rows; ++y) screen.set(right, y, Colour::Blue);
        for (int i = 0; i < rows / 4; ++i)
            screen.set(right - 1, std::clamp(std::round(muzzle_) + i, 0.0, rows - 1.0), failed_ ? Colour::Failed : flash_ > 0 ? Colour::White : Colour::Blue);
    }

private:
    struct Ion { double x, y; Colour colour; };

    void fire_(std::size_t n) {
        std::uniform_real_distribution<double> jitter(-0.6, 0.6);
        for (std::size_t i = 0; i < n; ++i)
            flying_.push_back({size_.width - 3.0, muzzle_ + jitter(random_), current_ == Colour::Grey ? Colour::White : current_});
        flash_ = 0.15;
    }

    Size size_;
    double middle_;
    std::mt19937_64 random_;
    std::vector<Colour> deposit_;
    std::vector<Ion> flying_;
    Colour current_ = Colour::Grey;
    double t_ = 0, muzzle_, flash_ = 0;
    bool failed_ = false;
};

}  // namespace

std::unique_ptr<Animation> make_ions(std::uint64_t seed, Size size) { return std::make_unique<Ions>(seed, size); }

// ─── snake ───────────────────────────────────────────────

namespace {

using Cell = std::pair<int, int>;

// It takes the shortest free path to its food. A part that begins drops a food in its colour, and what grows
// after that meal keeps the colour, so the body records the parts the work has reached.
class Snake final : public Animation {
public:
    Snake(std::uint64_t seed, Size size) : size_(size), random_(seed) {
        reset_();
        food_ = place_();
    }

    void part(Colour c) override { meals_.push_back({place_(), c}); }

    void update(const Input& in) override {
        failed_ = in.failed;
        length_ = 4 + static_cast<std::size_t>(in.fraction * 30);
        due_ += in.dt;
        if (failed_ || due_ < (in.finished > 0 ? 0.05 : 0.25)) return;
        due_ = 0;
        auto step = towards_(meals_.empty() ? food_ : meals_.front().first);
        if (!step) step = anywhere_();
        if (!step) { reset_(); return; }
        body_.push_front(*step);
        if (!meals_.empty() && *step == meals_.front().first) {
            eaten_ = meals_.front().second;
            meals_.pop_front();
        } else if (*step == food_) {
            food_ = place_();
        }
        colours_.push_front(eaten_);
        while (body_.size() > length_) body_.pop_back();
        while (colours_.size() > body_.size()) colours_.pop_back();
    }

    void draw(Screen& screen) const override {
        screen.set(food_.first, food_.second, Colour::Dark);
        for (const auto& [cell, colour] : meals_) screen.set(cell.first, cell.second, colour);
        for (std::size_t i = 0; i < body_.size(); ++i)
            screen.set(body_[i].first, body_[i].second, failed_ ? Colour::Failed : i == 0 ? Colour::BrightGreen : i < colours_.size() ? colours_[i] : Colour::Grey);
    }

private:
    Cell place_() {
        std::vector<Cell> free;
        for (int at = 0; at < size_.width * size_.height; ++at)
            if (const Cell c{at / size_.height, at % size_.height}; !std::ranges::contains(body_, c)) free.push_back(c);
        if (free.empty()) return {0, 0};
        return free[std::uniform_int_distribution<std::size_t>(0, free.size() - 1)(random_)];
    }

    Cell moved_(Cell c, Cell by) const { return {(c.first + by.first + size_.width) % size_.width, c.second + by.second}; }

    std::optional<Cell> towards_(Cell target) const {
        const Cell head = body_.front();
        const std::set<Cell> blocked(body_.begin(), body_.end() - 1);
        std::map<Cell, Cell> from{{head, head}};
        std::deque<Cell> open{head};
        while (!open.empty() && open.front() != target) {
            const Cell at = open.front();
            open.pop_front();
            for (const Cell by : {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}}) {
                const Cell next = moved_(at, by);
                if (next.second < 0 || next.second >= size_.height || from.contains(next) || blocked.contains(next)) continue;
                from.emplace(next, at);
                open.push_back(next);
            }
        }
        if (!from.contains(target) || target == head) return std::nullopt;
        Cell step = target;
        while (from.at(step) != head) step = from.at(step);
        return step;
    }

    std::optional<Cell> anywhere_() const {
        const std::set<Cell> blocked(body_.begin(), body_.end() - 1);
        for (const Cell by : {Cell{1, 0}, Cell{0, 1}, Cell{0, -1}, Cell{-1, 0}})
            if (const Cell next = moved_(body_.front(), by); next.second >= 0 && next.second < size_.height && !blocked.contains(next)) return next;
        return std::nullopt;
    }

    void reset_() {
        body_ = {{6, 1}, {5, 1}, {4, 1}, {3, 1}};
        colours_.assign(4, Colour::Grey);
    }

    Size size_;
    std::mt19937_64 random_;
    std::deque<Cell> body_;
    std::deque<Colour> colours_;
    std::deque<std::pair<Cell, Colour>> meals_;
    Cell food_{0, 0};
    Colour eaten_ = Colour::Grey;
    std::size_t length_ = 4;
    double due_ = 0;
    bool failed_ = false;
};

// Eight cells a second, open at the left and right, walled above and below. A wall or the body ends the
// round; the screen shows it for a second.
class SnakeGame final : public Game {
public:
    SnakeGame(std::uint64_t seed, Size size) : size_(size), random_(seed) { reset_(); }

    void part(Colour c) override { meals_.push_back({place_(), c}); }

    void key(Key k) override {
        const Cell want = k == Key::Up ? Cell{0, -1} : k == Key::Down ? Cell{0, 1} : k == Key::Left ? Cell{-1, 0} : k == Key::Right ? Cell{1, 0} : heading_;
        if (want.first != -heading_.first || want.second != -heading_.second) next_ = want;
    }

    void update(const Input& in) override {
        if (over_ > 0) {
            over_ -= in.dt;
            if (over_ <= 0) reset_();
            return;
        }
        due_ += in.dt;
        while (due_ >= kPeriod && over_ <= 0) {
            due_ -= kPeriod;
            step_();
        }
    }

    void draw(Screen& screen) const override {
        screen.set(food_.first, food_.second, Colour::Grey);
        for (const auto& [cell, colour] : meals_) screen.set(cell.first, cell.second, colour);
        for (std::size_t i = 0; i < body_.size(); ++i)
            screen.set(body_[i].first, body_[i].second, over_ > 0 ? Colour::Failed : i == 0 ? Colour::BrightGreen : i < colours_.size() ? colours_[i] : Colour::Green);
    }

    int score() const override { return score_; }
    int best() const override { return best_; }

private:
    static constexpr double kPeriod = 0.125;

    void reset_() {
        body_ = {{6, 1}, {5, 1}, {4, 1}, {3, 1}};
        colours_.assign(4, Colour::Green);
        heading_ = next_ = {1, 0};
        score_ = 0;
        over_ = due_ = 0;
        food_ = place_();
    }

    Cell place_() {
        std::vector<Cell> free;
        for (int at = 0; at < size_.width * size_.height; ++at)
            if (const Cell c{at / size_.height, at % size_.height}; !std::ranges::contains(body_, c)) free.push_back(c);
        if (free.empty()) return {0, 0};
        return free[std::uniform_int_distribution<std::size_t>(0, free.size() - 1)(random_)];
    }

    void step_() {
        heading_ = next_;
        const Cell head{(body_.front().first + heading_.first + size_.width) % size_.width, body_.front().second + heading_.second};
        const bool wall = head.second < 0 || head.second >= size_.height;
        if (wall || std::ranges::contains(body_.begin(), body_.end() - 1, head)) {
            best_ = std::max(best_, score_);
            over_ = 1.0;
            return;
        }
        body_.push_front(head);
        Colour grown = colours_.empty() ? Colour::Green : colours_.front();
        const bool meal = !meals_.empty() && head == meals_.front().first, food = !meal && head == food_;
        if (meal) {
            grown = meals_.front().second;
            meals_.pop_front();
        }
        if (food) food_ = place_();
        colours_.push_front(grown);
        if (!meal && !food) {
            body_.pop_back();
            colours_.pop_back();
            return;
        }
        ++score_;
        best_ = std::max(best_, score_);
    }

    Size size_;
    std::mt19937_64 random_;
    std::deque<Cell> body_;
    std::deque<Colour> colours_;
    std::deque<std::pair<Cell, Colour>> meals_;
    Cell food_{0, 0}, heading_{1, 0}, next_{1, 0};
    double due_ = 0, over_ = 0;
    int score_ = 0, best_ = 0;
};

}  // namespace

std::unique_ptr<Animation> make_snake(std::uint64_t seed, Size size) { return std::make_unique<Snake>(seed, size); }
std::unique_ptr<Game> make_snake_game(std::uint64_t seed, Size size) { return std::make_unique<SnakeGame>(seed, size); }

// ─── stack ───────────────────────────────────────────────

namespace {

using Cell = std::pair<int, int>;
using Shape = std::vector<Cell>;

// The seven pieces, each with its turns and its colour.
struct Kind { std::vector<Shape> turns; Colour colour; };

const std::vector<Kind>& kinds_() {
    static const std::vector<Kind> kinds{
        {{{{0, 0}, {1, 0}, {2, 0}, {3, 0}}, {{0, 0}, {0, 1}, {0, 2}, {0, 3}}}, Colour::BrightCyan},
        {{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}}, Colour::Yellow},
        {{{{0, 0}, {1, 0}, {2, 0}, {1, 1}}, {{0, 0}, {0, 1}, {0, 2}, {1, 1}}, {{1, 0}, {0, 1}, {1, 1}, {2, 1}}, {{1, 0}, {1, 1}, {1, 2}, {0, 1}}}, Colour::Magenta},
        {{{{1, 0}, {2, 0}, {0, 1}, {1, 1}}, {{0, 0}, {0, 1}, {1, 1}, {1, 2}}}, Colour::BrightGreen},
        {{{{0, 0}, {1, 0}, {1, 1}, {2, 1}}, {{1, 0}, {1, 1}, {0, 1}, {0, 2}}}, Colour::Red},
        {{{{0, 0}, {0, 1}, {0, 2}, {1, 2}}, {{0, 0}, {1, 0}, {2, 0}, {0, 1}}, {{0, 0}, {1, 0}, {1, 1}, {1, 2}}, {{2, 0}, {0, 1}, {1, 1}, {2, 1}}}, Colour::White},
        {{{{1, 0}, {1, 1}, {1, 2}, {0, 2}}, {{0, 0}, {0, 1}, {1, 1}, {2, 1}}, {{0, 0}, {1, 0}, {0, 1}, {0, 2}}, {{0, 0}, {1, 0}, {2, 0}, {2, 1}}}, Colour::Blue},
    };
    return kinds;
}

// Tetris on its side: pieces fall to the left and rest where they leave the fewest holes. At most three are in
// flight, and a burst of progress settles at once, so that the filled part follows the fraction within four
// pieces.
//
// EVERY LOOP THAT FILLS EITHER GROWS THE STACK OR ENDS. A stack keeps holes, so it can reach the right edge
// with fewer cells than the fraction asks for. A piece that has no place on the screen is therefore not made,
// and one that adds no cell ends the loop; a full stack stays as it is.
class Stack final : public Animation {
public:
    Stack(std::uint64_t seed, Size size) : size_(size), random_(seed) {}

    void update(const Input& in) override {
        failed_ = in.failed;
        if (!failed_) fill_(static_cast<std::size_t>(in.fraction * (size_.width - 6) * size_.height));
        const double by = (5.0 + std::min(6.0, static_cast<double>(in.finished) * 0.5)) * in.dt * 10;
        for (auto it = flying_.begin(); it != flying_.end();) {
            it->x = std::max(static_cast<double>(it->land), it->x - by);
            if (it->x > it->land) { ++it; continue; }
            settle_(*it);
            it = flying_.erase(it);
        }
    }

    void draw(Screen& screen) const override {
        for (const auto& [cell, colour] : cells_) screen.set(cell.first, cell.second, failed_ ? Colour::Failed : colour);
        for (const auto& p : flying_)
            for (const auto& [dx, dy] : p.shape) screen.set(p.x + dx, dy, p.colour);
    }

private:
    struct Piece { Shape shape; Colour colour; double x; int land; };

    void fill_(std::size_t target) {
        while (cells_.size() + 4 * flying_.size() + 16 <= target) {
            const auto piece = next_();
            const auto before = cells_.size();
            if (piece) settle_(*piece);
            if (cells_.size() == before) break;
        }
        while (flying_.size() < 3 && cells_.size() + 4 * (flying_.size() + 1) <= target) {
            auto piece = next_();
            if (!piece) break;
            flying_.push_back(std::move(*piece));
        }
    }

    bool taken_(Cell c) const {
        return cells_.contains(c) || std::ranges::any_of(flying_, [&](const Piece& p) { return std::ranges::contains(p.shape, Cell{c.first - p.land, c.second}); });
    }

    // Where a shape that slides in from the right comes to rest; none when a cell of it would be off the screen.
    std::optional<int> landing_(const Shape& s) const {
        int x = size_.width;
        const auto free = [&](int at) { return std::ranges::none_of(s, [&](Cell c) { return taken_({at + c.first, c.second}); }); };
        while (x > 0 && free(x - 1)) --x;
        if (std::ranges::any_of(s, [&](Cell c) { return x + c.first >= size_.width; })) return std::nullopt;
        return x;
    }

    // How bad a place is: the holes behind the shape, then how far it reaches.
    int cost_(const Shape& s, int land) const {
        const int least = land + std::ranges::min(s | std::views::keys), reach = land + std::ranges::max(s | std::views::keys);
        int holes = 0;
        for (const auto& [dx, dy] : s)
            for (int x = least; x < land + dx; ++x) holes += !taken_({x, dy}) && !std::ranges::contains(s, Cell{x - land, dy}) ? 1 : 0;
        return holes * 4 + reach;
    }

    // The next piece at its best place; none when no turn and row of its kind has one.
    std::optional<Piece> next_() {
        const auto& kind = kinds_()[std::uniform_int_distribution<std::size_t>(0, kinds_().size() - 1)(random_)];
        std::optional<std::pair<int, Piece>> best;
        const auto consider = [&](const Shape& turn, int down) {
            Shape s = turn;
            for (auto& cell : s) cell.second += down;
            const auto land = landing_(s);
            if (!land) return;
            const int cost = cost_(s, *land);
            if (!best || cost < best->first) best = {cost, Piece{std::move(s), kind.colour, static_cast<double>(size_.width), *land}};
        };
        for (const auto& turn : kind.turns)
            for (int down = 0; down + std::ranges::max(turn | std::views::values) < size_.height; ++down) consider(turn, down);
        if (!best) return std::nullopt;
        return std::move(best->second);
    }

    void settle_(const Piece& p) {
        for (const auto& [dx, dy] : p.shape) cells_[{p.land + dx, dy}] = p.colour;
    }

    Size size_;
    std::mt19937_64 random_;
    std::map<Cell, Colour> cells_;
    std::vector<Piece> flying_;
    bool failed_ = false;
};

// A piece enters at the right and falls one column every half second, faster as the score rises. A column
// filled from top to bottom goes, and scores one. A piece that cannot enter ends the round.
class StackGame final : public Game {
public:
    StackGame(std::uint64_t seed, Size size) : size_(size), random_(seed) { enter_(); }

    void key(Key k) override {
        if (over_ > 0 || !piece_) return;
        auto& p = *piece_;
        switch (k) {
            case Key::Up:    if (fits_(p.turn, p.x, p.y - 1)) --p.y; break;
            case Key::Down:  if (fits_(p.turn, p.x, p.y + 1)) ++p.y; break;
            case Key::Left:  while (fits_(p.turn, p.x - 1, p.y)) --p.x; lock_(); break;
            case Key::Right:
            case Key::Space: turn_(); break;
        }
    }

    void update(const Input& in) override {
        if (over_ > 0) {
            over_ -= in.dt;
            if (over_ <= 0) { cells_.clear(); score_ = 0; enter_(); }
            return;
        }
        due_ += in.dt;
        const double fall = std::max(0.1, 0.5 - 0.03 * score_);
        while (due_ >= fall && piece_) {
            due_ -= fall;
            if (fits_(piece_->turn, piece_->x - 1, piece_->y)) --piece_->x;
            else lock_();
        }
    }

    void draw(Screen& screen) const override {
        for (const auto& [cell, colour] : cells_) screen.set(cell.first, cell.second, over_ > 0 ? Colour::Failed : colour);
        if (!piece_) return;
        for (const auto& [dx, dy] : kinds_()[piece_->kind].turns[piece_->turn]) screen.set(piece_->x + dx, piece_->y + dy, kinds_()[piece_->kind].colour);
    }

    int score() const override { return score_; }
    int best() const override { return best_; }

private:
    struct Piece { std::size_t kind, turn; int x, y; };

    // Turned, and nudged back onto the board where the turn would leave it.
    void turn_() {
        auto& p = *piece_;
        const auto next = (p.turn + 1) % kinds_()[p.kind].turns.size();
        for (const int dy : {0, -1, 1, -2})
            if (fits_(next, p.x, p.y + dy)) { p.turn = next; p.y += dy; return; }
    }

    bool fits_(std::size_t turn, int x, int y) const {
        return std::ranges::all_of(kinds_()[piece_->kind].turns[turn], [&](Cell c) {
            const Cell at{x + c.first, y + c.second};
            return at.first >= 0 && at.first < size_.width && at.second >= 0 && at.second < size_.height && !cells_.contains(at);
        });
    }

    void enter_() {
        const auto kind = std::uniform_int_distribution<std::size_t>(0, kinds_().size() - 1)(random_);
        piece_ = Piece{kind, 0, size_.width - 4, 1};
        if (!fits_(0, piece_->x, piece_->y)) piece_->y = 0;
        if (fits_(0, piece_->x, piece_->y)) return;
        best_ = std::max(best_, score_);
        over_ = 1.0;
    }

    void lock_() {
        if (!piece_) return;
        for (const auto& [dx, dy] : kinds_()[piece_->kind].turns[piece_->turn]) cells_[{piece_->x + dx, piece_->y + dy}] = kinds_()[piece_->kind].colour;
        for (int x = size_.width - 1; x >= 0; --x) {
            const auto filled = std::ranges::count_if(cells_ | std::views::keys, [x](Cell c) { return c.first == x; });
            if (filled == size_.height) clear_(x);
        }
        best_ = std::max(best_, score_);
        enter_();
    }

    // The columns to the right close the gap.
    void clear_(int x) {
        std::map<Cell, Colour> left;
        for (const auto& [cell, colour] : cells_)
            if (cell.first != x) left[{cell.first > x ? cell.first - 1 : cell.first, cell.second}] = colour;
        cells_ = std::move(left);
        ++score_;
    }

    Size size_;
    std::mt19937_64 random_;
    std::map<Cell, Colour> cells_;
    std::optional<Piece> piece_;
    double due_ = 0, over_ = 0;
    int score_ = 0, best_ = 0;
};

}  // namespace

std::unique_ptr<Animation> make_stack(std::uint64_t seed, Size size) { return std::make_unique<Stack>(seed, size); }
std::unique_ptr<Game> make_stack_game(std::uint64_t seed, Size size) { return std::make_unique<StackGame>(seed, size); }

// ─── runner ───────────────────────────────────────────────

namespace {

// Cacti come from the right, faster as the score rises. One that is cleared scores, one that is touched ends
// the round. The ground is the lowest row.
class Runner final : public Game {
public:
    Runner(std::uint64_t seed, Size size) : size_(size), random_(seed) {}

    void key(Key k) override {
        if ((k == Key::Space || k == Key::Up) && y_ == 0 && over_ <= 0) speed_ = 14.0;
    }

    void update(const Input& in) override {
        t_ += in.dt;
        if (over_ > 0) {
            over_ -= in.dt;
            if (over_ <= 0) reset_();
            return;
        }
        for (auto& c : cacti_) c.x -= (14.0 + score_ * 0.6) * in.dt;
        while (!cacti_.empty() && cacti_.front().x < -1) {
            cacti_.pop_front();
            best_ = std::max(best_, ++score_);
        }
        if (cacti_.empty() || cacti_.back().x < size_.width - gap_) {
            cacti_.push_back({static_cast<double>(size_.width), std::uniform_int_distribution<int>(1, 2)(random_)});
            gap_ = std::uniform_int_distribution<int>(14, 26)(random_);
        }
        y_ = std::max(0.0, y_ + speed_ * in.dt);
        speed_ -= 60.0 * in.dt;
        if (y_ == 0) speed_ = std::max(speed_, 0.0);
        const bool hit = std::ranges::any_of(cacti_, [&](const Cactus& c) {
            const auto x = std::lround(c.x);
            return x >= kX && x <= kX + 3 && std::lround(y_) < c.height;
        });
        if (!hit) return;
        best_ = std::max(best_, score_);
        over_ = 1.0;
    }

    void draw(Screen& screen) const override {
        const int ground = size_.height - 1;
        for (int x = 0; x < size_.width; x += 3) screen.set(x, ground, Colour::Grey);
        for (const auto& c : cacti_)
            for (int h = 0; h < c.height; ++h) screen.set(c.x, ground - h, Colour::Green);
        static constexpr std::array<std::string_view, 3> kA{"..XX", "XXX.", ".X.X"}, kB{"..XX", "XXX.", "X.X."};
        const bool stride = y_ == 0 && static_cast<long>(t_ * 8) % 2;
        sprite(screen, kX, ground - 2 - std::round(y_), stride ? kB : kA, over_ > 0 ? Colour::Failed : Colour::White);
    }

    int score() const override { return score_; }
    int best() const override { return best_; }

private:
    struct Cactus { double x; int height; };
    static constexpr int kX = 3;

    void reset_() {
        cacti_.clear();
        y_ = speed_ = over_ = 0;
        score_ = 0;
        gap_ = 20;
    }

    Size size_;
    std::mt19937_64 random_;
    std::deque<Cactus> cacti_;
    double t_ = 0, y_ = 0, speed_ = 0, over_ = 0;
    int gap_ = 20, score_ = 0, best_ = 0;
};

}  // namespace

std::unique_ptr<Game> make_runner_game(std::uint64_t seed, Size size) { return std::make_unique<Runner>(seed, size); }

}  // namespace mcpplibs::cliui::dots
