#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using I = long long;
constexpr I limit = 1000000000000LL;
constexpr std::size_t max_rows = 1000000;

I timestamp(const std::string& s) {
    I n = 0;
    auto result = std::from_chars(s.data(), s.data() + s.size(), n);
    if (result.ec != std::errc{} || result.ptr != s.data() + s.size() ||
        s.empty() || s.front() == '-' || n < 0 || n > limit)
        throw std::runtime_error("expected a nonnegative integer <= 1000000000000");
    return n;
}

std::vector<std::vector<I>> read(const char* file, const char* header, bool pairs) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error(std::string("cannot open ") + file);
    auto line = [](std::istream& stream, std::string& row) {
        if (!std::getline(stream, row)) return false;
        if (!row.empty() && row.back() == '\r') row.pop_back();
        return true;
    };
    std::string row;
    if (!line(input, row) || row != header) throw std::runtime_error("incorrect CSV header");
    std::vector<std::vector<I>> out;
    while (line(input, row)) {
        try {
            if (out.size() >= max_rows) throw std::runtime_error("row limit exceeded");
            const auto comma = row.find(',');
            if (pairs != (comma != std::string::npos))
                throw std::runtime_error("wrong number of fields");
            if (pairs) out.push_back({timestamp(row.substr(0, comma)), timestamp(row.substr(comma+1))});
            else out.push_back({timestamp(row)});
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string(file) + ":" + std::to_string(out.size()+2) + ": " + e.what());
        }
    }
    if (!input.eof() || input.bad()) throw std::runtime_error("CSV read failure");
    return out;
}

// Compute a*b/c without ever forming a*b. All inputs are <= limit;
// in this program b <= 2*c, so quotient <= 2*a, remainder < c.
I rounded_ratio(I a, I b, I c) {
    I q = 0, r = 0;
    for (I bit = 1LL << 39; bit; bit >>= 1) {
        const I accum = 2*r + ((a & bit) ? b : 0);
        q = 2*q + accum/c;
        r = accum%c;
    }
    return q + (r*2 >= c);
}

int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::runtime_error("usage: sensor-clock-align SYNC.csv EVENTS.csv MAX_RESIDUAL");
        const auto max_residual = timestamp(argv[3]);
        const auto anchors = read(argv[1], "sensor_tick,reference_tick", true);
        const auto events = read(argv[2], "sensor_tick", false);
        if (anchors.size() < 2) throw std::runtime_error("at least two sync pairs required");
        for (std::size_t i=1; i<anchors.size(); ++i)
            if (anchors[i][0] <= anchors[i-1][0] || anchors[i][1] <= anchors[i-1][1])
                throw std::runtime_error("both anchor clocks must be strictly increasing; split resets first");
        const I s0=anchors.front()[0], s1=anchors.back()[0], r0=anchors.front()[1];
        const I ds=s1-s0, dr=anchors.back()[1]-r0;
        if (2*dr < ds || dr > 2*ds) throw std::runtime_error("scale outside supported range 0.5..2; use matching units");
        auto estimate = [&](I s) {
            const I d=s-s0;
            const I magnitude = rounded_ratio(std::abs(d), dr, ds);
            return r0 + (d < 0 ? -magnitude : magnitude);
        };
        I worst = 0;
        for (std::size_t i=1; i+1<anchors.size(); ++i)
            worst = std::max(worst, std::abs(anchors[i][1] - estimate(anchors[i][0])));
        const bool has_check = anchors.size() >= 3;
        const bool degraded = has_check && worst > max_residual;
        bool uncertain = !has_check || degraded;
        std::cout << "# offset_at_first_anchor_ticks=" << r0-s0 << '\n'
                  << "# scale=" << dr << '/' << ds << '\n'
                  << "# drift_ppm=" << std::fixed << std::setprecision(3)
                  << 1000000.0L * (dr-ds) / ds << '\n'
                  << "# max_interior_abs_residual=" << (has_check ? std::to_string(worst) : "unavailable") << '\n';
        for (std::size_t i=1; i+1<anchors.size(); ++i)
            std::cout << "# check_sensor_tick=" << anchors[i][0]
                      << " residual_ticks=" << anchors[i][1] - estimate(anchors[i][0]) << '\n';
        std::cout << "sensor_tick,aligned_reference_tick,range,calibration\n";
        for (const auto& row : events) {
            const I s=row.front();
            const bool outside=s<s0 || s>s1;
            uncertain = uncertain || outside;
            std::cout << s << ',' << estimate(s) << ',' << (outside ? "extrapolated" : "in_range") << ','
                      << (!has_check ? "unvalidated" : degraded ? "residual_exceeded" : "residual_within_limit") << '\n';
        }
        return uncertain ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}
