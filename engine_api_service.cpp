
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

using json = nlohmann::json;
using namespace std;

struct Material {
    string name;
    double densityKgM3 = 0.0;
    double tensileStrengthMPa = 0.0;
    double compressiveStrengthMPa = 0.0;
    double costCADPerKg = 0.0;
};

struct Result {
    string name;
    double densityKgM3 = 0.0;
    double strengthMPa = 0.0;
    double requiredAreaM2 = 0.0;
    double massKg = 0.0;
    double costCAD = 0.0;
    double strengthToWeight = 0.0;
    double strengthScore = 0.0;
    double costScore = 0.0;
    double balancedScore = 0.0;
    double rankingScore = 0.0;
};

string trim(const string& value) {
    const string whitespace = " \t\r\n";
    size_t first = value.find_first_not_of(whitespace);

    if (first == string::npos) {
        return "";
    }

    size_t last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

// Handles commas inside quoted CSV fields and escaped double quotes.
vector<string> parseCsvRow(const string& line) {
    vector<string> fields;
    string field;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char ch = line[i];

        if (ch == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                field += '"';
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (ch == ',' && !inQuotes) {
            fields.push_back(trim(field));
            field.clear();
        } else {
            field += ch;
        }
    }

    fields.push_back(trim(field));
    return fields;
}

double parseNumber(const string& value, const string& fieldName) {
    try {
        size_t used = 0;
        double number = stod(value, &used);

        if (used != value.size() || !isfinite(number)) {
            throw runtime_error("Invalid number in CSV field: " + fieldName);
        }

        return number;
    } catch (...) {
        throw runtime_error("Invalid or missing number in CSV field: " + fieldName);
    }
}

vector<Material> loadMaterials(const string& csvPath) {
    ifstream file(csvPath);

    if (!file.is_open()) {
        throw runtime_error("Could not open materials CSV file: " + csvPath);
    }

    string line;

    if (!getline(file, line)) {
        throw runtime_error("The materials CSV file is empty.");
    }

    // Expected column order:
    // name,density_kg_m3,youngs_modulus_GPa,poissons_ratio,
    // yield_strength_MPa,tensile_strength_MPa,compressive_strength_MPa,
    // shear_strength_MPa,cost_CAD_per_kg

    vector<Material> materials;
    int lineNumber = 1;

    while (getline(file, line)) {
        ++lineNumber;

        if (trim(line).empty()) {
            continue;
        }

        vector<string> fields = parseCsvRow(line);

        if (fields.size() < 9) {
            cerr << "Skipping CSV line " << lineNumber
                 << ": expected at least 9 columns.\n";
            continue;
        }

        try {
            Material material;
            material.name = fields[0];

            if (material.name.empty()) {
                throw runtime_error("Material name is empty.");
            }

            material.densityKgM3 = parseNumber(fields[1], "density_kg_m3");
            material.tensileStrengthMPa =
                parseNumber(fields[5], "tensile_strength_MPa");
            material.compressiveStrengthMPa =
                parseNumber(fields[6], "compressive_strength_MPa");
            material.costCADPerKg =
                parseNumber(fields[8], "cost_CAD_per_kg");

            if (material.densityKgM3 <= 0.0 ||
                material.tensileStrengthMPa <= 0.0 ||
                material.compressiveStrengthMPa <= 0.0 ||
                material.costCADPerKg < 0.0) {
                throw runtime_error("Density and strengths must be positive; cost cannot be negative.");
            }

            materials.push_back(material);
        } catch (const exception& e) {
            cerr << "Skipping CSV line " << lineNumber << ": "
                 << e.what() << '\n';
        }
    }

    if (materials.empty()) {
        throw runtime_error("No valid materials were loaded from the CSV file.");
    }

    return materials;
}

double getRequiredNumber(const json& request, const string& key) {
    if (!request.contains(key) || !request[key].is_number()) {
        throw runtime_error("Request is missing a numeric field: " + key);
    }

    double value = request[key].get<double>();

    if (!isfinite(value)) {
        throw runtime_error("Field must be a finite number: " + key);
    }

    return value;
}

string getLoadType(const json& request) {
    if (!request.contains("loadType")) {
        throw runtime_error("Request is missing field: loadType");
    }

    if (request["loadType"].is_string()) {
        string value = request["loadType"].get<string>();

        transform(value.begin(), value.end(), value.begin(),
                  [](unsigned char ch) { return static_cast<char>(tolower(ch)); });

        if (value == "tension" || value == "tensile") {
            return "tension";
        }

        if (value == "compression" || value == "compressive") {
            return "compression";
        }
    }

    if (request["loadType"].is_number_integer()) {
        int value = request["loadType"].get<int>();

        if (value == 1) return "tension";
        if (value == 2) return "compression";
    }

    throw runtime_error("loadType must be 'tension', 'compression', 1, or 2.");
}

json processRequest(const json& request, const vector<Material>& materials) {
    if (!request.is_object()) {
        throw runtime_error("Each request must be a JSON object.");
    }

    const string loadType = getLoadType(request);
    const double loadN = getRequiredNumber(request, "loadN");
    const double lengthM = getRequiredNumber(request, "lengthM");
    const double maxAreaM2 = getRequiredNumber(request, "maxAreaM2");
    const double safetyFactor = getRequiredNumber(request, "safetyFactor");

    int rankingPriority = 1;
    if (request.contains("rankingPriority")) {
        if (!request["rankingPriority"].is_number_integer()) {
            throw runtime_error("rankingPriority must be 1, 2, or 3.");
        }
        rankingPriority = request["rankingPriority"].get<int>();
    }

    int topN = 5;
    if (request.contains("topN")) {
        if (!request["topN"].is_number_integer()) {
            throw runtime_error("topN must be a whole number.");
        }
        topN = request["topN"].get<int>();
    }

    if (loadN <= 0.0) {
        throw runtime_error("loadN must be greater than zero.");
    }
    if (lengthM <= 0.0) {
        throw runtime_error("lengthM must be greater than zero.");
    }
    if (maxAreaM2 <= 0.0) {
        throw runtime_error("maxAreaM2 must be greater than zero.");
    }
    if (safetyFactor < 1.0) {
        throw runtime_error("safetyFactor must be at least 1.0.");
    }
    if (rankingPriority < 1 || rankingPriority > 3) {
        throw runtime_error("rankingPriority must be 1, 2, or 3.");
    }
    if (topN < 1) {
        throw runtime_error("topN must be at least 1.");
    }

    vector<Result> results;

    for (const Material& material : materials) {
        double strengthMPa =
            (loadType == "tension")
                ? material.tensileStrengthMPa
                : material.compressiveStrengthMPa;

        // Required area = load x safety factor / material strength.
        // Convert MPa to Pa using 1 MPa = 1,000,000 Pa.
        double requiredAreaM2 =
            (loadN * safetyFactor) / (strengthMPa * 1000000.0);

        // Exclude materials that need more area than the design allows.
        if (requiredAreaM2 > maxAreaM2) {
            continue;
        }

        double volumeM3 = requiredAreaM2 * lengthM;
        double massKg = material.densityKgM3 * volumeM3;
        double costCAD = massKg * material.costCADPerKg;

        // Specific strength = strength / density.
        // Convert MPa to Pa, then express the result in kN m/kg.
        // Numerically: MPa * 1000 / (kg/m^3) = kN m/kg.
        double strengthToWeight =
            (strengthMPa * 1000.0) / material.densityKgM3;

        Result result;
        result.name = material.name;
        result.densityKgM3 = material.densityKgM3;
        result.strengthMPa = strengthMPa;
        result.requiredAreaM2 = requiredAreaM2;
        result.massKg = massKg;
        result.costCAD = costCAD;
        result.strengthToWeight = strengthToWeight;

        results.push_back(result);
    }

    if (results.empty()) {
        json response;
        response["success"] = true;
        response["loadType"] = loadType;
        response["loadedMaterials"] = materials.size();
        response["feasibleCount"] = 0;
        response["message"] =
            "No materials meet the design requirements within the maximum area.";
        response["results"] = json::array();
        return response;
    }

    double minStrength = numeric_limits<double>::max();
    double maxStrength = numeric_limits<double>::lowest();
    double minCost = numeric_limits<double>::max();
    double maxCost = numeric_limits<double>::lowest();

    for (const Result& result : results) {
        minStrength = min(minStrength, result.strengthToWeight);
        maxStrength = max(maxStrength, result.strengthToWeight);
        minCost = min(minCost, result.costCAD);
        maxCost = max(maxCost, result.costCAD);
    }

    for (Result& result : results) {
        if (maxStrength > minStrength) {
            result.strengthScore =
                (result.strengthToWeight - minStrength) /
                (maxStrength - minStrength);
        } else {
            result.strengthScore = 1.0;
        }

        if (maxCost > minCost) {
            result.costScore =
                (maxCost - result.costCAD) / (maxCost - minCost);
        } else {
            result.costScore = 1.0;
        }

        // Balanced score gives equal weight to normalized strength-to-weight
        // and cost scores. All scores are dimensionless and range from 0 to 1.
        result.balancedScore =
            0.5 * result.strengthScore + 0.5 * result.costScore;

        // Ranking score is the normalized score for the selected priority.
        // Higher scores are always better, regardless of the selected priority.
        if (rankingPriority == 1) {
            result.rankingScore = result.strengthScore;
        } else if (rankingPriority == 2) {
            result.rankingScore = result.costScore;
        } else {
            result.rankingScore = result.balancedScore;
        }
    }

    sort(results.begin(), results.end(),
         [](const Result& a, const Result& b) {
             if (a.rankingScore != b.rankingScore) {
                 return a.rankingScore > b.rankingScore;
             }
             return a.name < b.name;
         });

    const size_t feasibleCount = results.size();

    if (static_cast<size_t>(topN) < results.size()) {
        results.resize(static_cast<size_t>(topN));
    }

    json outputResults = json::array();

    for (size_t i = 0; i < results.size(); ++i) {
        const Result& result = results[i];

        outputResults.push_back({
            {"rank", i + 1},
            {"name", result.name},
            {"strengthToWeightRatio", result.strengthToWeight},
            {"estimatedCostCAD", result.costCAD},
            {"balancedScore", result.balancedScore},
            {"rankingScore", result.rankingScore}
        });
    }

    string priorityName;
    if (rankingPriority == 1) {
        priorityName = "highest strength-to-weight ratio";
    } else if (rankingPriority == 2) {
        priorityName = "lowest estimated cost";
    } else {
        priorityName = "balanced strength-to-weight ratio and cost";
    }

    return {
        {"success", true},
        {"loadType", loadType},
        {"rankingPriority", rankingPriority},
        {"rankingMethod", priorityName},
        {"loadedMaterials", materials.size()},
        {"feasibleCount", feasibleCount},
        {"results", outputResults}
    };
}

int main(int argc, char* argv[]) {
    string csvPath = "materials.csv";

    // Optional CSV path: ./engine_api_service materials.csv
    if (argc >= 2) {
        csvPath = argv[1];
    }

    vector<Material> materials;

    try {
        materials = loadMaterials(csvPath);
    } catch (const exception& e) {
        // Keep standard output for JSON responses only.
        cerr << e.what() << '\n';
        return 1;
    }

    // Read one JSON request per line and return one JSON response per line.
    string line;

    while (getline(cin, line)) {
        if (trim(line).empty()) {
            continue;
        }

        try {
            json request = json::parse(line);
            json response = processRequest(request, materials);
            cout << response.dump() << '\n';
        } catch (const exception& e) {
            cout << json({
                {"success", false},
                {"error", e.what()}
            }).dump() << '\n';
        }

        cout.flush();
    }

    return 0;
}
