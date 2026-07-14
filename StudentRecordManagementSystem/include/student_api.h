#pragma once

#include <vector>
#include <map>
#include <string>

struct Student {
    int id{};
    std::string name;
    std::string course;
    double gpa{};
};

// Public API ("use API")
// UI (main.cpp) should call these functions; the API encapsulates data operations.
namespace student_api {

// Adds a student.
// Returns true if added, false if id already exists.
bool addStudent(std::vector<Student>& students,
                std::map<int, std::size_t>& idToIndex,
                const Student& s);

// Removes a student by id.
// Returns true if removed, false if id not found.
bool removeStudentById(std::vector<Student>& students,
                         std::map<int, std::size_t>& idToIndex,
                         int id);

// Gets a student by id.
// Returns true and copies to out if found; false otherwise.
bool getStudentById(const std::vector<Student>& students,
                     const std::map<int, std::size_t>& idToIndex,
                     int id,
                     Student& out);

// Sorts the vector using the selected key.
// kind: 1=id, 2=name, 3=gpa, 4=course
void sortStudents(std::vector<Student>& students, int kind);

// Filters students by course (exact match). Uses vector output.
std::vector<Student> filterByCourse(const std::vector<Student>& students,
                                      const std::string& course);

// Filters students by GPA range inclusive.
std::vector<Student> filterByGpaRange(const std::vector<Student>& students,
                                       double minGpa,
                                       double maxGpa);

// Binary search by id.
// Precondition: students must be sorted by id ascending.
// Returns pointer to found student or nullptr.
const Student* binarySearchById(const std::vector<Student>& students, int id);

} // namespace student_api

