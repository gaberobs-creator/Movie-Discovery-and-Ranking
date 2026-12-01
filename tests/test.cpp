// checks that the code gives correct answers, stops at the first failure

#include "movie_index.hpp"

#include <cstdlib>
#include <iostream>
#include <random>

// if x is false, print the line number and quit
#define CHECK(x) \
    if (!(x)) { std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; std::exit(1); }

// true if two top k results have the same movies and scores in the same order
static bool same(const std::vector<Scored>& a, const std::vector<Scored>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].movieId != b[i].movieId || a[i].score != b[i].score) return false;
    return true;
}

int main() {
    // test 1, csv reading
    // a title with a comma inside quotes and a windows line ending
    auto f = parseCsvRow("11,\"American President, The (1995)\",Comedy\r");
    CHECK(f.size() == 3 && f[1] == "American President, The (1995)" && f[2] == "Comedy");
    // quotes inside a quoted field
    CHECK(parseCsvRow("1,\"say \"\"hi\"\"\",x")[1] == "say \"hi\"");

    // test 2, heap vs sort on 500 random lists
    // 1. each list has 0 to 59 movies
    // 2. scores are only 0 to 4 so there are lots of ties
    // 3. try k of 0, 1, 5, 59 and 100, including k bigger than the list
    std::mt19937 rng(1);
    for (int trial = 0; trial < 500; ++trial) {
        std::vector<Scored> c;
        int n = rng() % 60;
        for (int i = 0; i < n; ++i) c.push_back({double(rng() % 5), i});
        for (std::size_t k : {0, 1, 5, 59, 100}) CHECK(same(topKHeap(c, k), topKSort(c, k)));
    }

    // test 3, a tiny catalog with 3 movies
    Catalog cat({{1, "A", {"Drama"}}, {2, "B", {"Comedy", "Drama"}}, {3, "C", {"Comedy"}}});
    // scan and hash must agree, including things that dont exist
    for (int id : {1, 2, 3, 99}) CHECK(cat.findScan(id) == cat.findHash(id));
    for (const char* g : {"Drama", "Comedy", "None"}) CHECK(cat.genreScan(g) == cat.genreHash(g));
    // nothing is rated yet so there is nothing to rank
    CHECK(cat.candidates(25).empty());

    // test 4, adding ratings
    CHECK(cat.addRatingHash(1, 5.0) && cat.addRatingScan(2, 3.0));
    // unknown id, too high and too low must all be rejected
    CHECK(!cat.addRatingHash(99, 4.0) && !cat.addRatingHash(1, 6.0) && !cat.addRatingScan(1, 0.0));

    // test 5, scores worked out by hand
    // the average of all ratings is (5 + 3) / 2 = 4
    CHECK(cat.globalMean() == 4.0);
    // with m = 1
    // movie 1 is (5 + 1 x 4) / (1 + 1) = 4.5
    // movie 2 is (3 + 1 x 4) / (1 + 1) = 3.5
    // movie 3 has no ratings so it is left out
    auto c = cat.candidates(1);
    CHECK(c.size() == 2 && c[0].score == 4.5 && c[1].score == 3.5);
    // movies 2 and 3 are comedies but only 2 is rated
    CHECK(cat.candidates(1, "Comedy").size() == 1);

    std::cout << "All tests passed\n";
}
