#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>

#include "student_api.h"

using student_api::addStudent;
using student_api::removeStudentById;
using student_api::getStudentById;
using student_api::sortStudents;
using student_api::filterByCourse;
using student_api::filterByGpaRange;
using student_api::binarySearchById;

static void printStudent(const Student& s) {
    std::cout << "ID:" << s.id
              << " | Name:" << s.name
              << " | Course:" << s.course
              << " | GPA:" << std::fixed << std::setprecision(2) << s.gpa;
}

static void listAll(const std::vector<Student>& students) {
    if (students.empty()) {
        std::cout << "No students available.\n";
        return;
    }
    std::cout << "\n--- Students (" << students.size() << ") ---\n";
    for (const auto& s : students) {
        printStudent(s);
        std::cout << "\n";
    }
}

static void rebuildIndex(const std::vector<Student>& students,
                           std::map<int, std::size_t>& idToIndex) {
    idToIndex.clear();
    for (std::size_t i = 0; i < students.size(); ++i) {
        idToIndex[students[i].id] = i;
    }
}

static void saveToFile(const std::string& path, const std::vector<Student>& students) {
    std::ofstream out(path);
    if (!out) {
        std::cout << "Failed to open file for writing: " << path << "\n";
        return;
    }
    for (const auto& s : students) {
        // CSV-like: id,name,course,gpa
        out << s.id << ',' << s.name << ',' << s.course << ',' << s.gpa << '\n';
    }
    std::cout << "Saved " << students.size() << " students to " << path << "\n";
}

static void loadFromFile(const std::string& path,
                           std::vector<Student>& students,
                           std::map<int, std::size_t>& idToIndex) {
    std::ifstream in(path);
    if (!in) {
        std::cout << "Failed to open file for reading: " << path << "\n";
        return;
    }

    students.clear();
    idToIndex.clear();

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);

        std::string token;
        Student s;

        std::getline(ss, token, ','); s.id = std::stoi(token);
        std::getline(ss, s.name, ',');
        std::getline(ss, s.course, ',');
        std::getline(ss, token, ',');
        s.gpa = std::stod(token);

        addStudent(students, idToIndex, s);
    }

    std::cout << "Loaded " << students.size() << " students from " << path << "\n";
}

int main() {
    std::vector<Student> students;
    std::map<int, std::size_t> idToIndex;

    // Seed sample (optional but helpful)
    (void)addStudent(students, idToIndex, Student{1001, "Alice", "Math", 3.75});
    (void)addStudent(students, idToIndex, Student{1002, "Bob", "CS", 3.90});
    (void)addStudent(students, idToIndex, Student{1003, "Chloe", "Physics", 3.40});

    while (true) {
        std::cout << "\n===== Student Record Management System =====\n";
        std::cout << "1) Add student\n";
        std::cout << "2) Remove student by ID\n";
        std::cout << "3) Get student by ID (map)\n";
        std::cout << "4) Sort students\n";
        std::cout << "5) Filter by course\n";
        std::cout << "6) Filter by GPA range\n";
        std::cout << "7) Binary search by ID (requires sorted by ID)\n";
        std::cout << "8) List all\n";
        std::cout << "9) Save to file\n";
        std::cout << "10) Load from file\n";
        std::cout << "0) Exit\n";

        std::cout << "Select: ";
        int choice;
        if (!(std::cin >> choice)) break;

        if (choice == 0) break;

        if (choice == 1) {
            Student s;
            std::cout << "Enter ID: ";
            std::cin >> s.id;
            std::cout << "Enter name: ";
            std::cin.ignore(1024, '\n');
            std::getline(std::cin, s.name);
            std::cout << "Enter course: ";
            std::getline(std::cin, s.course);
            std::cout << "Enter GPA: ";
            std::cin >> s.gpa;

            if (addStudent(students, idToIndex, s)) {
                std::cout << "Added successfully.\n";
            } else {
                std::cout << "Student with that ID already exists.\n";
            }
        }
        else if (choice == 2) {
            int id;
            std::cout << "Enter ID to remove: ";
            std::cin >> id;
            if (removeStudentById(students, idToIndex, id)) {
                std::cout << "Removed.\n";
            } else {
                std::cout << "ID not found.\n";
            }
        }
        else if (choice == 3) {
            int id;
            std::cout << "Enter ID to search: ";
            std::cin >> id;
            Student out;
            if (getStudentById(students, idToIndex, id, out)) {
                std::cout << "Found: ";
                printStudent(out);
                std::cout << "\n";
            } else {
                std::cout << "ID not found.\n";
            }
        }
        else if (choice == 4) {
            std::cout << "Sort by: 1) ID 2) Name 3) GPA 4) Course: ";
            int kind;
            std::cin >> kind;
            sortStudents(students, kind);
            // sorting breaks idToIndex positions, so rebuild
            rebuildIndex(students, idToIndex);
            std::cout << "Sorted.\n";
        }
        else if (choice == 5) {
            std::cout << "Enter course (exact match): ";
            std::cin.ignore(1024, '\n');
            std::string course;
            std::getline(std::cin, course);
            auto res = filterByCourse(students, course);
            if (res.empty()) {
                std::cout << "No students found for that course.\n";
            } else {
                std::cout << "\n--- Filter result (" << res.size() << ") ---\n";
                for (const auto& s : res) {
                    printStudent(s);
                    std::cout << "\n";
                }
            }
        }
        else if (choice == 6) {
            double minGpa, maxGpa;
            std::cout << "Enter min GPA: ";
            std::cin >> minGpa;
            std::cout << "Enter max GPA: ";
            std::cin >> maxGpa;
            auto res = filterByGpaRange(students, minGpa, maxGpa);
            if (res.empty()) {
                std::cout << "No students in that GPA range.\n";
            } else {
                std::cout << "\n--- Filter result (" << res.size() << ") ---\n";
                for (const auto& s : res) {
                    printStudent(s);
                    std::cout << "\n";
                }
            }
        }
        else if (choice == 7) {
            // binary search by ID, precondition: sorted by ID ascending
            sortStudents(students, 1);
            rebuildIndex(students, idToIndex);

            int id;
            std::cout << "Enter ID to binary-search: ";
            std::cin >> id;
            const Student* found = binarySearchById(students, id);
            if (found) {
                std::cout << "Found: ";
                printStudent(*found);
                std::cout << "\n";
            } else {
                std::cout << "ID not found.\n";
            }
        }
        else if (choice == 8) {
            listAll(students);
        }
        else if (choice == 9) {
            std::string path;
            std::cout << "Enter save file path (e.g., data.txt): ";
            std::cin.ignore(1024, '\n');
            std::getline(std::cin, path);
            saveToFile(path, students);
        }
        else if (choice == 10) {
            std::string path;
            std::cout << "Enter load file path (e.g., data.txt): ";
            std::cin.ignore(1024, '\n');
            std::getline(std::cin, path);
            loadFromFile(path, students, idToIndex);
        }
        else {
            std::cout << "Invalid choice.\n";
        }
    }

    return 0;
}

