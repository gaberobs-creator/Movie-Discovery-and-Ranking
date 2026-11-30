#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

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



int main(int argc, char* argv[]) {
    string dataDir = "data/ml-latest-small";
    if (argc > 1) dataDir = argv[1];

    vector<Movie> movies;
    vector<Rating> ratings;

    if (!loadMovies(dataDir + "/movies.csv", movies)) return 1;
    if (!loadRatings(dataDir + "/ratings.csv", ratings)) return 1;

    cout << "Loaded " << movies.size() << " movies\n";
    cout << "Loaded " << ratings.size() << " ratings\n";

    if (!movies.empty()) {
        cout << "\nFirst movie:\n";
        cout << movies[0].id << " | " << movies[0].title << " | " << movies[0].genres << "\n";
    }

    if (!ratings.empty()) {
        cout << "\nFirst rating:\n";
        cout << "user " << ratings[0].userId << " rated movie " << ratings[0].movieId
             << " a " << ratings[0].score << "\n";
    }


    // compute average ratings for each movie
    unordered_map<int, pair<int, double>> totals;  // movieId -> (count, sum)

for (int i = 0; i < ratings.size(); i++) {
    int movieId = ratings[i].movieId;
    totals[movieId].first++;                     // count
    totals[movieId].second += ratings[i].score;  // sum
}

unordered_map<int, double> averages;  // movieId -> average rating

for (auto& entry : totals) {
    if (entry.second.first >= 50) {
        averages[entry.first] = entry.second.second / entry.second.first;
    }
}

//print top 10 movies by average rating
vector<pair<int, double>> avgVec(averages.begin(), averages.end());
sort(avgVec.begin(), avgVec.end(), [](const pair<int, double>& a, const pair<int, double>& b) {
    return a.second > b.second;  // sort by average rating (descending)
});
for (int i = 0; i < min(10, (int)avgVec.size()); i++) {
    cout << "Movie ID: " << avgVec[i].first << ", Average Rating: " << avgVec[i].second << "\n";
}

    // Experiment ideas go below:
    // - hash index: unordered_map<int, Movie> keyed by movie id
    // - full scan: plain for loop over ratings to compare against the hash lookup

    return 0;
}