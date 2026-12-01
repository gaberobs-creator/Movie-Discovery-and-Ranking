// the core of the project, loading, top k, indexes and scoring

#include "movie_index.hpp"

#include <algorithm>
#include <fstream>
#include <queue>
#include <sstream>
#include <stdexcept>

// split one csv line into its fields
std::vector<std::string> parseCsvRow(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        // two quotes in a row inside quotes means one real quote
        if (c == '"' && quoted && i + 1 < line.size() && line[i + 1] == '"') {
            field += '"';
            ++i;
        } else if (c == '"') {
            // entering or leaving a quoted field
            quoted = !quoted;
        } else if (c == ',' && !quoted) {
            // a comma outside quotes ends the field, titles can have commas inside
            fields.push_back(field);
            field.clear();
        } else if (c != '\r' || i + 1 != line.size()) {  // drop the windows line ending
            field += c;
        }
    }

    fields.push_back(field);
    return fields;
}

// open a csv file and skip the header row
static std::ifstream openCsv(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) throw std::runtime_error("Could not open " + file.string());
    std::string header;
    std::getline(in, header);
    return in;
}

// read every movie, columns are id, title, genres
std::vector<Movie> loadMovies(const std::filesystem::path& file) {
    std::ifstream in = openCsv(file);
    std::vector<Movie> movies;
    std::string line;
    while (std::getline(in, line)) {
        auto fields = parseCsvRow(line);
        // skip rows that are missing columns
        if (fields.size() < 3) continue;
        Movie movie;
        movie.id = std::stoi(fields[0]);
        movie.title = fields[1];
        // genres are separated by | so split them into a list
        std::stringstream genres(fields[2]);
        std::string genre;
        while (std::getline(genres, genre, '|')) movie.genres.push_back(genre);
        movies.push_back(std::move(movie));
    }
    return movies;
}

// read every rating, we keep user id, movie id and value, not the timestamp
std::vector<Rating> loadRatings(const std::filesystem::path& file) {
    std::ifstream in = openCsv(file);
    std::vector<Rating> ratings;
    std::string line;
    while (std::getline(in, line)) {
        auto f = parseCsvRow(line);
        if (f.size() < 4) continue;
        ratings.push_back({std::stoi(f[0]), std::stoi(f[1]), std::stod(f[2])});
    }
    return ratings;
}

// top k with a heap
// 1. takes movies that candidates already gave a bayesian score
// 2. keeps only the best k seen so far, with the worst of them on top
//    a new movie only gets in if it beats that worst one
//    ties go to the smaller id
// 3. this takes o(n log k) and o(k) extra space, sorting everything would be o(n log n)
std::vector<Scored> topKHeap(const std::vector<Scored>& candidates, std::size_t k) {
    // also keeps us from reading the top of an empty heap
    if (k == 0) return {};
    // top is the movie that ranks last
    std::priority_queue<Scored, std::vector<Scored>, decltype(&ranksBefore)> heap(ranksBefore);
    for (const Scored& s : candidates) {
        if (heap.size() < k) {
            // still filling up
            heap.push(s);
        } else if (ranksBefore(s, heap.top())) {
            // swap out the worst
            heap.pop();
            heap.push(s);
        }
    }
    // the heap hands them out worst first, so fill the list from the back
    std::vector<Scored> result(heap.size());
    for (std::size_t i = result.size(); i-- > 0;) {
        result[i] = heap.top();
        heap.pop();
    }
    return result;
}

// top k by sorting, same answer as the heap, used to compare the two
// o(n log n) time and o(n) extra space
std::vector<Scored> topKSort(const std::vector<Scored>& candidates, std::size_t k) {
    // copy so we dont change the original
    std::vector<Scored> all = candidates;
    // sort everything, even the movies we will throw away
    std::sort(all.begin(), all.end(), ranksBefore);
    // keep the first k, or all of them if there are fewer than k
    all.resize(std::min(k, all.size()));
    return all;
}

// build both indexes once when the catalog is created
Catalog::Catalog(std::vector<Movie> movies) : movies_(std::move(movies)) {
    // make room up front so the hash table doesnt keep resizing
    byId_.reserve(movies_.size());
    for (std::size_t i = 0; i < movies_.size(); ++i) {
        const Movie& movie = movies_[i];
        // id index, movie id to its position in the list
        if (!byId_.emplace(movie.id, i).second)
            throw std::invalid_argument("Duplicate movie id " + std::to_string(movie.id));
        // genre index, add this movie id under each of its genres
        for (const std::string& g : movie.genres) byGenre_[g].push_back(movie.id);
        // running totals used for the average of all ratings
        sum_ += movie.ratingSum;
        count_ += movie.ratingCount;
    }
}

// find by scanning, check movies one at a time, o(n)
const Movie* Catalog::findScan(int id) const {
    for (const Movie& movie : movies_)
        if (movie.id == id) return &movie;
    return nullptr;
}

// find with the hash index, jump straight to it
// o(1) on average, o(n) in the worst case if many ids collide
const Movie* Catalog::findHash(int id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? nullptr : &movies_[it->second];
}

// genre search by scanning, check the genre list of every movie
std::vector<int> Catalog::genreScan(const std::string& genre) const {
    std::vector<int> ids;
    for (const Movie& movie : movies_)
        if (std::find(movie.genres.begin(), movie.genres.end(), genre) != movie.genres.end())
            ids.push_back(movie.id);
    return ids;
}

// genre search with the index, the list is already built
// we only pay to copy the matching ids
std::vector<int> Catalog::genreHash(const std::string& genre) const {
    auto it = byGenre_.find(genre);
    return it == byGenre_.end() ? std::vector<int>{} : it->second;
}

// add one rating to a movie, we keep a sum and count instead of every rating
bool Catalog::apply(Movie* movie, double value) {
    // reject unknown movies and values outside 0.5 to 5
    if (!movie || !(value >= 0.5 && value <= 5.0)) return false;
    // update this movie
    movie->ratingSum += value;
    ++movie->ratingCount;
    // update the totals for all ratings
    sum_ += value;
    ++count_;
    return true;
}

// these two only differ in how they find the movie
// const cast lets us edit the movie that find gave back as read only
bool Catalog::addRatingScan(int movieId, double value) {
    return apply(const_cast<Movie*>(findScan(movieId)), value);
}

bool Catalog::addRatingHash(int movieId, double value) {
    return apply(const_cast<Movie*>(findHash(movieId)), value);
}

// give each movie its bayesian score, this is what top k picks from
// score = [sum of ratings + pretend ratings (25) x average of all ratings in dataset (3.5)]
//         / (total ratings including pretend ratings)
// when you have less ratings, you get close to the average, 3.5, and it pulls low rated
// movies up toward it too. if you have a lot of ratings, the 25 pretend ones barely affect you
std::vector<Scored> Catalog::candidates(double m, const std::string& genre) const {
    std::vector<Scored> out;
    // average of all ratings, worked out once
    const double mean = globalMean();
    // helper that scores one movie
    auto add = [&](const Movie& movie) {
        // movies with no ratings are left out
        if (movie.ratingCount)
            out.push_back({(movie.ratingSum + m * mean) / (movie.ratingCount + m), movie.id});
    };
    if (genre.empty()) {
        // no genre given, score every movie
        for (const Movie& movie : movies_) add(movie);
    } else {
        // only score the movies in that genre, using both indexes
        for (int id : genreHash(genre)) add(*findHash(id));
    }
    return out;
}
