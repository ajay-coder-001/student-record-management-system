#include "student_api.h"

#include <algorithm>

namespace student_api {

bool addStudent(std::vector<Student>& students,
                 std::map<int, std::size_t>& idToIndex,
                 const Student& s) {
    if (idToIndex.find(s.id) != idToIndex.end()) {
        return false; // duplicate id
    }
    std::size_t idx = students.size();
    students.push_back(s);
    idToIndex[s.id] = idx;
    return true;
}

bool removeStudentById(std::vector<Student>& students,
                        std::map<int, std::size_t>& idToIndex,
                        int id) {
    auto it = idToIndex.find(id);
    if (it == idToIndex.end()) return false;

    std::size_t removeIdx = it->second;
    std::size_t lastIdx = students.size() - 1;

    // swap-with-last to keep removal O(1)
    if (removeIdx != lastIdx) {
        students[removeIdx] = students[lastIdx];
        idToIndex[students[removeIdx].id] = removeIdx;
    }
    students.pop_back();
    idToIndex.erase(it);
    return true;
}

bool getStudentById(const std::vector<Student>& students,
                      const std::map<int, std::size_t>& idToIndex,
                      int id,
                      Student& out) {
    auto it = idToIndex.find(id);
    if (it == idToIndex.end()) return false;
    out = students[it->second];
    return true;
}

void sortStudents(std::vector<Student>& students, int kind) {
    switch (kind) {
        case 1: // id
            std::sort(students.begin(), students.end(),
                      [](const Student& a, const Student& b) { return a.id < b.id; });
            break;
        case 2: // name
            std::sort(students.begin(), students.end(),
                      [](const Student& a, const Student& b) { return a.name < b.name; });
            break;
        case 3: // gpa
            std::sort(students.begin(), students.end(),
                      [](const Student& a, const Student& b) { return a.gpa > b.gpa; });
            break;
        case 4: // course
            std::sort(students.begin(), students.end(),
                      [](const Student& a, const Student& b) { return a.course < b.course; });
            break;
        default:
            // default: by id
            std::sort(students.begin(), students.end(),
                      [](const Student& a, const Student& b) { return a.id < b.id; });
    }
}

std::vector<Student> filterByCourse(const std::vector<Student>& students,
                                     const std::string& course) {
    std::vector<Student> res;
    for (const auto& s : students) {
        if (s.course == course) res.push_back(s);
    }
    return res;
}

std::vector<Student> filterByGpaRange(const std::vector<Student>& students,
                                      double minGpa,
                                      double maxGpa) {
    std::vector<Student> res;
    for (const auto& s : students) {
        if (s.gpa >= minGpa && s.gpa <= maxGpa) res.push_back(s);
    }
    return res;
}

const Student* binarySearchById(const std::vector<Student>& students, int id) {
    std::size_t n = students.size();
    std::size_t low = 0;
    std::size_t high = n;

    // lower_bound-like loop using only binary-search idea (no extra algorithms).
    while (low < high) {
        std::size_t mid = low + (high - low) / 2;
        if (students[mid].id < id) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }

    if (low < n && students[low].id == id) {
        return &students[low];
    }
    return nullptr;
}

} // namespace student_api

