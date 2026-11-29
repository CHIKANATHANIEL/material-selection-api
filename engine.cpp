/*
Copyright 2026 Chika Nathaniel
Material Selection Assistant
Software Development Project
ENGR 5200G: Programming Methodology and Abstraction for Engineers
Fall 2026

Problem statement:
Selecting a material for an axially loaded member requires meeting design
requirements while balancing strength-to-weight ratio and cost, including
giving them equal weight. This software helps identify suitable candidate
materials for the specified design.

Objective:
Screen candidate materials for a constant cross-sectional area under axial
tension or compression, then rank feasible materials according to the
selected priority:

1. Highest strength-to-weight ratio (kN*m/kg)
2. Lowest estimated material cost (CAD)
3. Balanced strength-to-weight ratio and cost (50:50, dimensionless)

Scope and limitations:
This is a preliminary material-screening tool for bars under axial load.
It does not assess buckling, fatigue, stress concentrations, manufacturing
constraints, or other failure modes.

This is the original C++ program, designed to run interactively in the
Linux/Ubuntu terminal.
*/

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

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

string trim(const string &value) {
  const string whitespace = " \t\r\n";
  size_t first = value.find_first_not_of(whitespace);

  if (first == string::npos) {
    return "";
  }

  size_t last = value.find_last_not_of(whitespace);
  return value.substr(first, last - first + 1);
}

// Handles commas inside quoted CSV fields and escaped double quotes.
vector<string> parseCsvRow(const string &line) {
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

double parseNumber(const string &value, const string &fieldName) {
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

vector<Material> loadMaterials(const string &csvPath) {
  ifstream file(csvPath);

  if (!file.is_open()) {
    throw runtime_error("Could not open materials CSV file: " + csvPath);
  }

  string line;

  if (!getline(file, line)) {
    throw runtime_error("The materials CSV file is empty.");
  }

  // The Column order: from the materials.csv file where the materails
  // properties are stored in the following order:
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
      material.costCADPerKg = parseNumber(fields[8], "cost_CAD_per_kg");

      if (material.densityKgM3 <= 0.0 || material.tensileStrengthMPa <= 0.0 ||
          material.compressiveStrengthMPa <= 0.0 ||
          material.costCADPerKg < 0.0) {
        throw runtime_error(
            "Density and strengths must be positive; cost cannot be negative.");
      }

      materials.push_back(material);
    } catch (const exception &e) {
      cerr << "Skipping CSV line " << lineNumber << ": " << e.what() << '\n';
    }
  }

  if (materials.empty()) {
    throw runtime_error("No valid materials were loaded from the CSV file.");
  }

  return materials;
}

// Collects and validates a numeric value from the terminal.
double getRequiredNumber(const string &prompt) {
  double value;

  while (true) {
    cout << prompt;

    if (cin >> value && isfinite(value)) {
      return value;
    }

    cout << "Invalid input. Please enter a valid number.\n";

    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
  }
}

// Collects and validates the selected load type before useing for calculations.
string getLoadType() {
  int choice;

  while (true) {
    cout << "\nSelect load type:\n";
    cout << "1. Tension\n";
    cout << "2. Compression\n";
    cout << "Enter your choice (1 or 2): ";

    if (cin >> choice) {
      if (choice == 1) {
        return "tension";
      }

      if (choice == 2) {
        return "compression";
      }
    }

    cout << "Invalid choice. Please enter 1 or 2.\n";

    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
  }
}

// Collects and validates the design priority.
int getRankingPriority() {
  int choice;

  while (true) {
    cout << "\nSelect design priority:\n";
    cout << "1. Highest strength-to-weight ratio\n";
    cout << "2. Lowest estimated cost\n";
    cout << "3. Balanced strength-to-weight ratio and cost\n";
    cout << "Enter your choice (1, 2 or 3): ";

    if (cin >> choice && choice >= 1 && choice <= 3) {
      return choice;
    }

    cout << "Invalid choice. Please enter 1, 2 or 3.\n";

    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
  }
}

// Collects and validates the search-again response.
char getSearchAgain() {
  char choice;

  while (true) {
    cout << "\nWould you like to search again? (Y/N): ";

    if (cin >> choice) {
      if (choice == 'Y' || choice == 'y' || choice == 'N' || choice == 'n') {
        return choice;
      }
    }

    cout << "Invalid choice. Please enter Y or N.\n";

    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
  }
}

// Processes the design requirements and ranks feasible materials.
vector<Result> processRequest(const string &loadType, double loadN,
                              double lengthM, double maxAreaM2,
                              double safetyFactor, int rankingPriority,
                              int topN, const vector<Material> &materials,
                              size_t &feasibleCount) {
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

  for (const Material &material : materials) {
    double strengthMPa = (loadType == "tension")
                             ? material.tensileStrengthMPa
                             : material.compressiveStrengthMPa;

    // Required cross-sectional area = load x safety factor divided by material
    // strength, that is the equation: (loadN * safetyFactor) / (strengthMPa *
    // 1000000.0)
    //
    // Load is in N.
    // Material strength is in MPa = N/mm^2.
    //
    // Required area in mm^2:
    // (loadN x safetyFactor) / strengthMPa.
    //
    // Convert mm^2 to m^2 by dividing by 1,000,000.

    double requiredAreaM2 = (loadN * safetyFactor) / (strengthMPa * 1000000.0);

    // Exclude materials that need more area than the design allows.
    if (requiredAreaM2 > maxAreaM2) {
      continue;
    }

    // Volume = cross-sectional area x length.
    // Units: m^2 x m = m^3.
    double volumeM3 = requiredAreaM2 * lengthM;

    // Mass = density x volume.
    // Units: kg/m^3 x m^3 = kg.
    double massKg = material.densityKgM3 * volumeM3;

    // Estimated material cost = mass x cost per kilogram.
    // Units: kg x CAD/kg = CAD.
    double costCAD = massKg * material.costCADPerKg;

    // Specific strength = strength / density.
    //
    // Convert MPa to Pa:
    // 1 MPa = 1,000,000 Pa.
    //
    // Convert Pa to kN/m^2:
    // 1 kN/m^2 = 1,000 Pa.
    //
    // Therefore:
    // Specific strength = strengthMPa x 1000 / densityKgM3.
    //
    // Unit: kN*m/kg.

    double strengthToWeight = (strengthMPa * 1000.0) / material.densityKgM3;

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

  // Record the total number of feasible materials before limiting the results
  // to the top 5 best choices.
  feasibleCount = results.size();

  if (results.empty()) {
    return results;
  }

  double minStrength = numeric_limits<double>::max();
  double maxStrength = numeric_limits<double>::lowest();
  double minCost = numeric_limits<double>::max();
  double maxCost = numeric_limits<double>::lowest();

  for (const Result &result : results) {
    minStrength = min(minStrength, result.strengthToWeight);
    maxStrength = max(maxStrength, result.strengthToWeight);

    minCost = min(minCost, result.costCAD);
    maxCost = max(maxCost, result.costCAD);
  }

  for (Result &result : results) {
    if (maxStrength > minStrength) {
      result.strengthScore =
          (result.strengthToWeight - minStrength) / (maxStrength - minStrength);
    } else {
      result.strengthScore = 1.0;
    }

    if (maxCost > minCost) {
      result.costScore = (maxCost - result.costCAD) / (maxCost - minCost);
    } else {
      result.costScore = 1.0;
    }

    // Balanced score gives equal weight to normalized strength-to-weight and
    // cost. All scores are dimensionless and range from 0 to 1.
    result.balancedScore = 0.5 * result.strengthScore + 0.5 * result.costScore;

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

  sort(results.begin(), results.end(), [](const Result &a, const Result &b) {
    if (a.rankingScore != b.rankingScore) {
      return a.rankingScore > b.rankingScore;
    }

    return a.name < b.name;
  });

  // Keep only the top 5 results.
  if (static_cast<size_t>(topN) < results.size()) {
    results.resize(static_cast<size_t>(topN));
  }

  return results;
}

// Displays the selected materials in the terminal.
void displayResults(const vector<Result> &results, const string &loadType,
                    int rankingPriority, size_t loadedMaterials,
                    size_t feasibleCount) {
  cout << "\n========================================\n";
  cout << "       MATERIAL SELECTION RESULTS\n";
  cout << "========================================\n";

  cout << "Axial load type: "
       << (loadType == "tension" ? "Tension" : "Compression") << '\n';

  cout << "Ranking priority: ";

  if (rankingPriority == 1) {
    cout << "Highest strength-to-weight ratio\n";
  } else if (rankingPriority == 2) {
    cout << "Lowest estimated cost\n";
  } else {
    cout << "Balanced strength-to-weight ratio and cost\n";
  }

  cout << "Loaded materials: " << loadedMaterials << '\n';
  cout << "Feasible materials: " << feasibleCount << '\n';

  if (results.empty()) {
    cout << "\nNo materials meet the design requirements "
         << "within the maximum area.\n";
    return;
  }

  cout << "\nTop " << results.size() << " feasible materials:\n\n";

  cout << left << setw(6) << "Rank" << setw(35) << "Material" << right
       << setw(20) << "Specific Strength" << setw(20) << "Estimated Cost"
       << setw(18) << "Balanced Score" << setw(18) << "Ranking Score" << '\n';

  cout << left << setw(6) << "" << setw(35) << "" << right << setw(20)
       << "(kN*m/kg)" << setw(20) << "(CAD)" << setw(18) << "(dimensionless)"
       << setw(18) << "(dimensionless)" << '\n';

  cout << string(117, '-') << '\n';

  cout << fixed << setprecision(4);

  for (size_t i = 0; i < results.size(); ++i) {
    const Result &result = results[i];

    cout << left << setw(6) << i + 1 << setw(35) << result.name << right
         << setw(20) << result.strengthToWeight << setw(20) << result.costCAD
         << setw(18) << result.balancedScore << setw(18) << result.rankingScore
         << '\n';
  }

  cout << string(117, '-') << '\n';

  cout << "\nNote: Results are ranked according to the selected "
       << "design priority.\n";
}

int main(int argc, char *argv[]) {
  string csvPath = "materials.csv";

  // Optional CSV path: ./material_selection materials.csv
  if (argc >= 2) {
    csvPath = argv[1];
  }

  vector<Material> materials;

  try {
    materials = loadMaterials(csvPath);
  } catch (const exception &e) {
    cerr << e.what() << '\n';
    return 1;
  }

  cout << "========================================\n";
  cout << "       MATERIAL SELECTION ASSISTANT\n";
  cout << "========================================\n";

  cout << "\nLoaded materials: " << materials.size() << '\n';

  // Automatically display the top 5 feasible materials.
  const int topN = 5;

  char searchAgain = 'Y';

  while (searchAgain == 'Y' || searchAgain == 'y') {
    try {
      // Collect the design requirements by the engineer or user(s).
      string loadType = getLoadType();

      double loadN = getRequiredNumber("\nEnter the axial load (N): ");

      double lengthM = getRequiredNumber("Enter the design length (m): ");

      double maxAreaM2 =
          getRequiredNumber("Enter the cross-sectional area (m^2): ");

      double safetyFactor = getRequiredNumber(
          "Enter the safety factor (Must be greater than or equal to 1): ");

      // Collecting the design priority based on what is most important to the
      // engineer or user.
      int rankingPriority = getRankingPriority();

      // Process the design requirements and display the results.
      size_t feasibleCount = 0;

      vector<Result> results =
          processRequest(loadType, loadN, lengthM, maxAreaM2, safetyFactor,
                         rankingPriority, topN, materials, feasibleCount);

      displayResults(results, loadType, rankingPriority, materials.size(),
                     feasibleCount);

    } catch (const exception &e) {
      cout << "\nError: " << e.what() << '\n';
    }

    // Ask whether to perform another material selection.
    searchAgain = getSearchAgain();

    cout << '\n';
  }

  cout << "Thank you for using the Material Selection Assistant, Powered by "
          "Chika Nathaniel, Ontario Tech University.\n";

  return 0;
}
