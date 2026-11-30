#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <chrono>

using namespace std;

struct Movie {
    int id;
    string title;
    string genres;
};

struct Rating {
    int userId;
    int movieId;
    double score;
    long long timestamp;
};

// Splits one CSV line into fields.
// Handles quoted fields like "American President, The (1995)" that contain commas.
vector<string> parseCsvRow(const string& line) {
    vector<string> fields;
    string field;
    bool inQuotes = false;
    int n = line.size();

    for (int i = 0; i < n; i++) {
        char c = line[i];

        if (c == '"' && inQuotes && i + 1 < n && line[i + 1] == '"') {
            field += '"';   // "" inside quotes means a literal quote
            i++;
        } else if (c == '"') {
            inQuotes = !inQuotes;
        } else if (c == ',' && !inQuotes) {
            fields.push_back(field);
            field = "";
        } else {
            field += c;
        }
    }

    fields.push_back(field);
    return fields;
}

bool loadMovies(const string& path, vector<Movie>& movies) {
    ifstream file(path);
    if (!file) {
        cerr << "Could not open " << path << "\n";
        return false;
    }

    string line;
    getline(file, line);  // skip header

    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings

        vector<string> f = parseCsvRow(line);
        if (f.size() >= 3) {
            Movie m;
            m.id = stoi(f[0]);
            m.title = f[1];
            m.genres = f[2];
            movies.push_back(m);
        }
    }
    return true;
}

bool loadRatings(const string& path, vector<Rating>& ratings) {
    ifstream file(path);
    if (!file) {
        cerr << "Could not open " << path << "\n";
        return false;
    }

    string line;
    getline(file, line);  // skip header

    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        vector<string> f = parseCsvRow(line);
        if (f.size() >= 4) {
            Rating r;
            r.userId = stoi(f[0]);
            r.movieId = stoi(f[1]);
            r.score = stod(f[2]);
            r.timestamp = stoll(f[3]);
            ratings.push_back(r);
        }
    }
    return true;
}

// ---------------------------------------------------------------
// HASH SIDE   (totals: movieId -> (count, sum))
// ---------------------------------------------------------------

double hashLookup(const unordered_map<int, pair<int, double>>& totals, int movieId) {
    auto it = totals.find(movieId);
    if (it != totals.end() && it->second.first > 0) {
        return it->second.second / it->second.first;  // sum / count
    }
    return -1;
}

void hashAddRating(unordered_map<int, pair<int, double>>& totals, int movieId, double score) {
    auto it = totals.find(movieId);
    if (it != totals.end()) {
        it->second.first++;
        it->second.second += score;
    } else {
        totals[movieId] = {1, score};
    }
}

void hashDeleteMovie(unordered_map<int, pair<int, double>>& totals, int movieId) {
    totals.erase(movieId);
}

// ---------------------------------------------------------------
// SCAN SIDE   (loops over the ratings vector every time)
// ---------------------------------------------------------------

double scanLookup(const vector<Rating>& ratings, int movieId) {
    int count = 0;
    double sum = 0;

    for (const auto& r : ratings) {
        if (r.movieId == movieId) {
            count++;
            sum += r.score;
        }
    }

    return count > 0 ? sum / count : -1;
}

void scanAddRating(vector<Rating>& ratings, Rating r) {
    ratings.push_back(r);
}

void scanDeleteMovie(vector<Rating>& ratings, int movieId) {
    ratings.erase(remove_if(ratings.begin(), ratings.end(), [movieId](const Rating& r) {
        return r.movieId == movieId;
    }), ratings.end());
}

// ---------------------------------------------------------------
// OTHER
// ---------------------------------------------------------------

// Top 10 code (only movies with at least 50 ratings)
void printTop10(const unordered_map<int, pair<int, double>>& totals) {
    unordered_map<int, double> averages;  // movieId -> average rating

    for (auto& entry : totals) {
        if (entry.second.first >= 50) {
            averages[entry.first] = entry.second.second / entry.second.first;
        }
    }

    vector<pair<int, double>> avgVec(averages.begin(), averages.end());
    sort(avgVec.begin(), avgVec.end(), [](const pair<int, double>& a, const pair<int, double>& b) {
        return a.second > b.second;  // sort by average rating (descending)
    });

    for (int i = 0; i < min(10, (int)avgVec.size()); i++) {
        cout << "Movie ID: " << avgVec[i].first << ", Average Rating: " << avgVec[i].second << "\n";
    }
}

void runBenchmark(const vector<Rating>& ratings) {
    if (ratings.empty()) {
        cout << "No ratings loaded.\n";
        return;
    }

    const int Q = 1000;     // number of lookups per trial
    const int TRIALS = 5;   // repeat and average, because one run is noisy

    // pick Q movie ids that exist, spread evenly through the ratings
    // (both methods get the exact same list so the comparison is fair)
    vector<int> queryIds;
    int step = (int)ratings.size() / Q;
    if (step < 1) step = 1;
    for (int i = 0; i < (int)ratings.size() && (int)queryIds.size() < Q; i += step) {
        queryIds.push_back(ratings[i].movieId);
    }

    double buildTotal = 0;   // ms, added up over all trials
    double hashTotal = 0;
    double scanTotal = 0;
    double sink = 0;         // we use the results so the compiler can't skip the loops
    bool allMatch = true;

    for (int t = 0; t < TRIALS; t++) {
        // time: building the hash index from all the ratings
        auto start = chrono::steady_clock::now();

        unordered_map<int, pair<int, double>> totals;
        for (int i = 0; i < (int)ratings.size(); i++) {
            totals[ratings[i].movieId].first++;
            totals[ratings[i].movieId].second += ratings[i].score;
        }

        auto end = chrono::steady_clock::now();
        buildTotal += chrono::duration<double, milli>(end - start).count();

        // time: all the hash lookups
        start = chrono::steady_clock::now();
        for (int i = 0; i < (int)queryIds.size(); i++) {
            sink += hashLookup(totals, queryIds[i]);
        }
        end = chrono::steady_clock::now();
        hashTotal += chrono::duration<double, milli>(end - start).count();

        // time: all the scan lookups
        start = chrono::steady_clock::now();
        for (int i = 0; i < (int)queryIds.size(); i++) {
            sink += scanLookup(ratings, queryIds[i]);
        }
        end = chrono::steady_clock::now();
        scanTotal += chrono::duration<double, milli>(end - start).count();

        // correctness check (outside the timers, first trial only)
        if (t == 0) {
            for (int i = 0; i < (int)queryIds.size(); i++) {
                double h = hashLookup(totals, queryIds[i]);
                double s = scanLookup(ratings, queryIds[i]);
                if (h - s > 1e-9 || s - h > 1e-9) allMatch = false;
            }
        }
    }

    double buildMs = buildTotal / TRIALS;
    double hashMs = hashTotal / TRIALS;
    double scanMs = scanTotal / TRIALS;
    int numQueries = (int)queryIds.size();

    cout << "\n--- Benchmark: " << ratings.size() << " ratings, "
         << numQueries << " lookups, average of " << TRIALS << " trials ---\n";
    cout << "Hash build:   " << buildMs << " ms\n";
    cout << "Hash lookups: " << hashMs << " ms total, "
         << hashMs * 1000 / numQueries << " us each\n";
    cout << "Scan lookups: " << scanMs << " ms total, "
         << scanMs * 1000 / numQueries << " us each\n";
    cout << "Results match: " << (allMatch ? "yes" : "NO - something is wrong") << "\n";
    cout << "(checksum " << sink << ")\n";
}

int main(int argc, char* argv[]) {
    string dataDir = "data/ml-latest-small";
    if (argc > 1) dataDir = argv[1];

    vector<Movie> movies;
    vector<Rating> ratings;

    if (!loadMovies(dataDir + "/movies.csv", movies)) return 1;
    if (!loadRatings(dataDir + "/ratings.csv", ratings)) return 1;

    cout << "Loaded " << movies.size() << " movies\n";
    cout << "Loaded " << ratings.size() << " ratings\n";

    // build the hash index once: movieId -> (count, sum)
    unordered_map<int, pair<int, double>> totals;

    for (int i = 0; i < ratings.size(); i++) {
        int movieId = ratings[i].movieId;
        totals[movieId].first++;                     // count
        totals[movieId].second += ratings[i].score;  // sum
    }

    int choice;
    do {
        cout << "\n===== Movie Menu =====\n";
        cout << "1. Look up a movie's average rating\n";
        cout << "2. Add a rating\n";
        cout << "3. Delete a movie\n";
        cout << "4. Print top 10 movies\n";
        cout << "5. Run benchmark\n";
        cout << "6. Parse Movie Name from ID\n";
        cout << "0. Quit\n";
        cout << "Choice: ";

        if (!(cin >> choice)) {   // not a number, reset and ask again
            cin.clear();
            cin.ignore(1000, '\n');
            choice = -1;
        }

        if (choice == 1) {
            int movieId;
            cout << "Movie ID: ";
            cin >> movieId;

            double hashResult = hashLookup(totals, movieId);
            double scanResult = scanLookup(ratings, movieId);

            cout << "Hash: " << hashResult << "\n";
            cout << "Scan: " << scanResult << "\n";
        }
        else if (choice == 2) {
            int movieId;
            double score;
            cout << "Movie ID: ";
            cin >> movieId;
            cout << "Score (0.5 - 5.0): ";
            cin >> score;

            Rating r;
            r.userId = 0;
            r.movieId = movieId;
            r.score = score;
            r.timestamp = 0;

            hashAddRating(totals, movieId, score);
            scanAddRating(ratings, r);
            cout << "Rating added.\n";
        }
        else if (choice == 3) {
            int movieId;
            cout << "Movie ID to delete: ";
            cin >> movieId;

            hashDeleteMovie(totals, movieId);
            scanDeleteMovie(ratings, movieId);
            cout << "Movie deleted.\n";
        }
        else if (choice == 4) {
            printTop10(totals);
        }
        else if (choice == 5) {
            runBenchmark(ratings);
        }
        else if (choice == 6) {
            int movieId;
            cout << "Movie ID: ";
            cin >> movieId;

            auto it = find_if(movies.begin(), movies.end(), [movieId](const Movie& m) {
                return m.id == movieId;
            });

            if (it != movies.end()) {
                cout << "Movie Name: " << it->title << "\n";
            } else {
                cout << "Movie not found.\n";
            }
        }
        else if (choice != 0) {
            cout << "Invalid choice.\n";
        }

    } while (choice != 0);
    return 0;
}
