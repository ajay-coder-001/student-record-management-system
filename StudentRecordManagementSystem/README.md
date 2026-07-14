# Student Record Management System (C++ / STL)

Console app that manages student records using only the requested techniques:
- `std::vector` for storing students
- `std::map` for efficient ID lookup
- sorting via `std::sort`
- binary search via a binary-search-by-ID routine
- filtering by course and GPA range

It also uses an explicit **API layer** (`include/student_api.h` + `src/student_api.cpp`).

## Project structure
- `include/student_api.h` : public API (functions for add/remove/get/sort/filter/search)
- `src/student_api.cpp` : implementation
- `src/main.cpp` : UI / menu

## Build (example with MinGW / g++)
From `StudentRecordManagementSystem/`:

```bat
g++ -std=c++17 .\src\main.cpp .\src\student_api.cpp -I.\include -o student_app
```

## Run
```bat
student_app
```

## File format for save/load
When saving, each line is:

`id,name,course,gpa`

Example:
`1001,Alice,Math,3.75`

## Notes on algorithms
- Map lookup gives fast `ID -> Student` retrieval.
- Binary search requires sorting by `id` first (the menu option sorts by ID before searching).
- After sorting, the internal `idToIndex` map is rebuilt to keep indices correct.

