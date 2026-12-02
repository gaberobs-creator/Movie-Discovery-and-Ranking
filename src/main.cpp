#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

struct Rating {
    int movie;
    int halfStars;
};

struct Summary {
    int movie;
    std::int64_t count = 0;
    std::int64_t total = 0;

    double average() const {
        if (count == 0) return 0.0;
        return total / (2.0 * count);
    }
};

class Catalog {
public:
    explicit Catalog(bool useIndex) : useHash(useIndex) {}

    void add(Rating rating) {
        const auto index = findSummaryIndex(rating.movie);
        if (index == summaries.size()) {
            if (useHash) moviePositions.emplace(rating.movie, index);
            summaries.push_back({rating.movie});
        }
        ++summaries[index].count;
        summaries[index].total += rating.halfStars;
    }

    Summary search(int movie) const {
        const auto index = findSummaryIndex(movie);
        if (index == summaries.size()) return Summary{movie};
        return summaries[index];
    }

    std::vector<Summary> top(std::size_t limit, int minimumRatings) const {
        std::vector<Summary> eligible;
        for (const auto& row : summaries) {
            if (row.count >= minimumRatings) eligible.push_back(row);
        }
        limit = std::min(limit, eligible.size());
        std::partial_sort(eligible.begin(), eligible.begin() + limit, eligible.end(),
                          [](const Summary& a, const Summary& b) {
            // Compare the averages without rounding.
            const auto left = a.total * b.count;
            const auto right = b.total * a.count;
            if (left != right) return left > right;
            if (a.count != b.count) return a.count > b.count;
            return a.movie < b.movie;
        });
        eligible.resize(limit);
        return eligible;
    }

    std::size_t size() const { return summaries.size(); }

private:
    std::size_t findSummaryIndex(int movieId) const {
        if (useHash) {
            const auto it = moviePositions.find(movieId);
            return it == moviePositions.end() ? summaries.size() : it->second;
        }
        // Look through the movie summaries one at a time.
        for (std::size_t index = 0; index < summaries.size(); ++index) {
            if (summaries[index].movie == movieId) return index;
        }
        return summaries.size();
    }

    bool useHash;
    std::vector<Summary> summaries;
    // Maps a movie ID to its spot in the vector.
    std::unordered_map<int, std::size_t> moviePositions;
};

std::ifstream openCsv(const std::string& path, const std::string& header) {
    std::ifstream file(path);
    std::string line;
    if (!std::getline(file, line)) throw std::runtime_error("Cannot read " + path);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != header) throw std::runtime_error("Unexpected header in " + path);
    return file;
}

std::unordered_map<int, std::string> loadTitles(const std::string& path) {
    auto file = openCsv(path, "movieId,title,genres");
    std::unordered_map<int, std::string> titles;
    std::string line;
    while (std::getline(file, line)) {
        const auto separator = line.find(',');
        if (separator == std::string::npos) throw std::runtime_error("Invalid movie row");
        std::size_t cursor = separator + 1;
        std::string title;
        if (line.at(cursor) == '"') {
            ++cursor;
            for (;;) {
                char character = line.at(cursor++);
                if (character == '"') {
                    if (line.at(cursor) == ',') break;
                    if (line.at(cursor++) != '"') throw std::runtime_error("Invalid quoted title");
                }
                title += character;
            }
        } else {
            const auto end = line.find(',', cursor);
            if (end == std::string::npos) throw std::runtime_error("Missing genres field");
            title = line.substr(cursor, end - cursor);
        }
        titles.emplace(std::stoi(line.substr(0, separator)), title);
    }
    return titles;
}

std::vector<Rating> loadRatings(const std::string& path,
                                const std::unordered_map<int, std::string>& titles) {
    auto file = openCsv(path, "userId,movieId,rating,timestamp");
    std::vector<Rating> ratings;
    std::string line, user, movie, score, timestamp;
    while (std::getline(file, line)) {
        std::istringstream row(line);
        if (!std::getline(row, user, ',') || !std::getline(row, movie, ',') ||
            !std::getline(row, score, ',') || !std::getline(row, timestamp)) {
            throw std::runtime_error("Invalid rating row");
        }
        const int id = std::stoi(movie);
        const double stars = std::stod(score) * 2;
        if (!titles.count(id) || !(stars >= 1 && stars <= 10) ||
            stars != static_cast<int>(stars)) {
            throw std::runtime_error("Invalid movie or rating");
        }
        ratings.push_back({id, static_cast<int>(stars)});
    }
    if (ratings.empty()) throw std::runtime_error("No ratings in dataset");
    return ratings;
}

using Clock = std::chrono::steady_clock;

struct Measurement {
    double buildMs;
    double lookupNs;
    std::size_t movies;
    std::int64_t checksum;
};

Measurement measure(bool useHash, const std::vector<Rating>& ratings,
                    std::size_t count, const std::vector<int>& queries) {
    const auto start = Clock::now();
    Catalog catalog(useHash);
    for (std::size_t i = 0; i < count; ++i) catalog.add(ratings[i]);
    const auto built = Clock::now();
    std::int64_t checksum = 0;
    for (int id : queries) {
        const auto result = catalog.search(id);
        checksum += result.total + result.count;
    }
    const auto done = Clock::now();
    return {std::chrono::duration<double, std::milli>(built - start).count(),
            std::chrono::duration<double, std::nano>(done - built).count() / queries.size(),
            catalog.size(), checksum};
}

void benchmark(std::vector<Rating>& ratings) {
    std::mt19937 random(350);
    std::shuffle(ratings.begin(), ratings.end(), random);
    std::cout << "ratings,movies,trial,approach,build_ms,lookup_ns_per_query,checksum\n";
    for (std::size_t count : {1000, 5000, 10000, 50000, 100000}) {
        if (count > ratings.size()) break;
        std::vector<int> ids;
        for (std::size_t i = 0; i < count; ++i) ids.push_back(ratings[i].movie);
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        std::uniform_int_distribution<std::size_t> pick(0, ids.size() - 1);
        std::vector<int> queries;
        for (int i = 0; i < 20000; ++i) queries.push_back(i % 5 == 0 ? -1 : ids[pick(random)]);
        for (int trial = 1; trial <= 7; ++trial) {
            const bool hashFirst = trial % 2 == 0;
            // Switch which approach runs first on each trial.
            const auto first = measure(hashFirst, ratings, count, queries);
            const auto second = measure(!hashFirst, ratings, count, queries);
            const auto& scan = hashFirst ? second : first;
            const auto& hash = hashFirst ? first : second;
            if (scan.checksum != hash.checksum || scan.movies != hash.movies) {
                throw std::runtime_error("Benchmark approaches disagree");
            }
            for (bool useHash : {false, true}) {
                const auto& result = useHash ? hash : scan;
                std::cout << count << ',' << result.movies << ',' << trial << ','
                          << (useHash ? "hash" : "scan") << ',' << result.buildMs << ','
                          << result.lookupNs << ',' << result.checksum << '\n';
            }
        }
    }
}

void demo(const std::vector<Rating>& ratings,
          const std::unordered_map<int, std::string>& titles) {
    Catalog scan(false), hash(true);
    for (auto rating : ratings) {
        scan.add(rating);
        hash.add(rating);
    }
    for (const auto& movie : titles) {
        const auto a = scan.search(movie.first);
        const auto b = hash.search(movie.first);
        if (a.count != b.count || a.total != b.total) {
            throw std::runtime_error("Search results disagree");
        }
    }
    std::cout << std::fixed << std::setprecision(3)
              << "Loaded " << titles.size() << " movies and " << ratings.size() << " ratings.\n";
    const int movie = ratings.front().movie;
    const auto before = hash.search(movie);
    std::cout << "Search: " << titles.at(movie) << " (" << movie << ") averages "
              << before.average() << " from " << before.count << " ratings.\n";
    const auto ranked = hash.top(10, 25);
    const auto baseline = scan.top(10, 25);
    if (ranked.size() != baseline.size()) throw std::runtime_error("Ranking sizes disagree");
    std::cout << "Top movies with at least 25 ratings:\n";
    for (std::size_t i = 0; i < ranked.size(); ++i) {
        const auto& row = ranked[i];
        if (row.movie != baseline[i].movie) throw std::runtime_error("Rankings disagree");
        std::cout << i + 1 << ". " << titles.at(row.movie) << " | "
                  << row.average() << " | " << row.count << " ratings\n";
    }
    const Rating sample{movie, 9};
    scan.add(sample);
    hash.add(sample);
    const auto after = hash.search(movie);
    const auto scanAfter = scan.search(movie);
    if (after.count != before.count + 1 || after.total != before.total + 9 ||
        after.count != scanAfter.count || after.total != scanAfter.total) {
        throw std::runtime_error("Insertion results disagree");
    }
    std::cout << "Insert: adding one synthetic 4.5-star rating changes movie " << movie
              << " to " << after.average() << " from " << after.count << " ratings.\n";
}

int main(int argc, char* argv[]) {
    if (argc != 3 || (std::string(argv[2]) != "demo" && std::string(argv[2]) != "bench")) {
        std::cerr << "Usage: movie_discovery <MovieLens directory> <demo|bench>\n";
        return 2;
    }
    try {
        const std::string directory = argv[1];
        const auto titles = loadTitles(directory + "/movies.csv");
        auto ratings = loadRatings(directory + "/ratings.csv", titles);
        if (std::string(argv[2]) == "demo") demo(ratings, titles);
        else benchmark(ratings);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
