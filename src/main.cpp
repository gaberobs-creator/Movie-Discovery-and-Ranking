// the interactive program, loads the data then answers commands
// the algorithms are in movie_index

#include "movie_index.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>

// commands are typed or piped in, one per line
int main(int argc, char* argv[]) try {
    // use the folder passed in, otherwise the default data folder
    const std::filesystem::path dir = argc > 1 ? argv[1] : "data/ml-latest-small";

    // bayesian average, used so a movie with only a few ratings cant jump to the top
    // score = [sum of ratings + pretend ratings (25) x average of all ratings in dataset (3.5)]
    //         / (total ratings including pretend ratings)
    // when you have less ratings, you get close to the average 3.5. this also means low rated stuff gets pulled up
    //  if you have a lot of ratings, the 25 pretend ones barely affect you
    // m is the number of pretend ratings, we will use 25
    const double m = 25.0;

    // start loading data

    // read movies csv and build the catalog
    // it builds two hash indexes, movie id to movie and genre to movie ids
    // so later we can jump to what we want instead of checking every movie
    Catalog catalog(loadMovies(dir / "movies.csv"));
    // read all ratings into a list
    const auto ratings = loadRatings(dir / "ratings.csv");
    std::size_t skipped = 0;
    // we dont store an average, each movie keeps a running sum and count
    // each rating finds its movie with the hash index (o(1) on average) and updates both
    // bad ones get counted as skipped
    for (const Rating& r : ratings)
        if (!catalog.addRatingHash(r.movieId, r.value)) ++skipped;

    // show what got loaded and the commands
    std::cout << "Loaded " << catalog.movies().size() << " movies, " << ratings.size()
              << " ratings (" << skipped << " skipped)\n"
              << "Commands: find ID | genre NAME | rate ID VALUE | top K [GENRE] | quit\n";
    // print decimals with 3 places
    std::cout << std::fixed << std::setprecision(3);

    // helper that prints one movie
    auto show = [&](const Movie& movie) {
        std::cout << movie.id << " | " << movie.title << " | ratings=" << movie.ratingCount;
        // skip the mean if there are no ratings so we dont divide by zero
        if (movie.ratingCount) std::cout << " mean=" << movie.ratingSum / movie.ratingCount;
        std::cout << '\n';
    };

    // command loop

    std::string line;
    while (std::getline(std::cin, line)) {
        // split the line into words
        std::istringstream in(line);
        std::string command;
        // skip blank lines
        if (!(in >> command)) continue;
        // echo the command so the output is easier to read
        std::cout << "\n> " << line << '\n';
        if (command == "quit") break;

        if (command == "find") {
            // look up one movie by id
            int id;
            if (!(in >> id)) { std::cout << "usage: find ID\n"; continue; }
            // pass nullptr if the id doesnt exist
            if (const Movie* movie = catalog.findHash(id)) show(*movie);
            else std::cout << "not found\n";
        } else if (command == "genre") {
            // count the movies in a genre
            std::string genre;
            // take the rest of the line as the genre name, case matters
            std::getline(in >> std::ws, genre);
            const auto ids = catalog.genreHash(genre);
            std::cout << ids.size() << " movies";
            if (!ids.empty()) std::cout << "; first 5:";
            std::cout << '\n';
            // show up to 5, these are not ranked
            for (std::size_t i = 0; i < ids.size() && i < 5; ++i) show(*catalog.findHash(ids[i]));
        } else if (command == "rate") {
            // add a rating, only kept until the program closes
            int id;
            double value;
            // reject missing input, unknown ids and values outside 0.5 to 5
            if (!(in >> id >> value) || !catalog.addRatingHash(id, value)) {
                std::cout << "rejected: need a known ID and a value from 0.5 to 5\n";
                continue;
            }
            show(*catalog.findHash(id));
        } else if (command == "top") {
            // show the k best movies
            // signed so we can catch negative numbers
            long long k;
            if (!(in >> k) || k < 0) { std::cout << "usage: top K [GENRE]\n"; continue; }
            // genre is optional, empty means all movies
            std::string genre;
            std::getline(in >> std::ws, genre);
            int rank = 0;
            // this is the main part of the project, its just the min heap system
            // 1. candidates gives every rated movie (or just the genre) its bayesian score
            // 2. topkheap keeps only the best k seen so far, with the worst of them on top
            //    a new movie only gets in if it beats that worst one
            //    ties go to the smaller id
            // 3. this takes o(n log k) for the heap, sorting everything would be o(n log n)
            for (const Scored& s : topKHeap(catalog.candidates(m, genre), k)) {
                std::cout << ++rank << ". score=" << s.score << "  ";
                show(*catalog.findHash(s.movieId));
            }
            // nothing was printed
            if (!rank) std::cout << "no results\n";
        } else {
            std::cout << "unknown command\n";
        }
    }
// print any error, like a missing data file, and exit with failure
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << '\n';
    return 1;
}
