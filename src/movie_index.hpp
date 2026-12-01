// the shared header, lists the data types and functions the other files use
// the function bodies are in movie_index.cpp

// only include this file once
#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

// one movie and its running rating totals
struct Movie {
    int id = 0;
    std::string title;
    std::vector<std::string> genres;
    // we keep a sum and count instead of every rating
    double ratingSum = 0.0;
    std::uint32_t ratingCount = 0;
};

// one row from the ratings file
struct Rating {
    int userId = 0;
    int movieId = 0;
    double value = 0.0;
};

// a movie id with its score, this is what top k works on
struct Scored {
    double score;
    int movieId;
};

// should a rank above b
// 1. higher score goes first
// 2. on a tie the smaller id goes first
// so the heap and the sort always give the same answer
inline bool ranksBefore(const Scored& a, const Scored& b) {
    return a.score != b.score ? a.score > b.score : a.movieId < b.movieId;
}

// reading the data
std::vector<std::string> parseCsvRow(const std::string& line);
std::vector<Movie> loadMovies(const std::filesystem::path& file);
std::vector<Rating> loadRatings(const std::filesystem::path& file);

// two ways to get the best k, same input and same output so we can compare them
std::vector<Scored> topKHeap(const std::vector<Scored>& candidates, std::size_t k);
std::vector<Scored> topKSort(const std::vector<Scored>& candidates, std::size_t k);

// holds all the movies and the indexes
class Catalog {
public:
    explicit Catalog(std::vector<Movie> movies);

    // find a movie by id, scan vs hash index, nullptr if it doesnt exist
    const Movie* findScan(int id) const;
    const Movie* findHash(int id) const;

    // get the movie ids in a genre, scan vs hash index
    std::vector<int> genreScan(const std::string& genre) const;
    std::vector<int> genreHash(const std::string& genre) const;

    // add a rating, false if the id is unknown or the value is outside 0.5 to 5
    bool addRatingScan(int movieId, double value);
    bool addRatingHash(int movieId, double value);

    // bayesian scores for rated movies, empty genre means all movies
    // the formula is explained above this function in movie_index.cpp
    std::vector<Scored> candidates(double m, const std::string& genre = "") const;

    const std::vector<Movie>& movies() const { return movies_; }
    // average of all ratings, 0 if there are none
    double globalMean() const { return count_ ? sum_ / count_ : 0.0; }

private:
    // shared by both add rating functions
    bool apply(Movie* movie, double value);

    std::vector<Movie> movies_;
    // movie id to its position in movies_
    std::unordered_map<int, std::size_t> byId_;
    // genre name to the ids of its movies
    std::unordered_map<std::string, std::vector<int>> byGenre_;
    // totals across all ratings
    double sum_ = 0.0;
    std::uint64_t count_ = 0;
};
