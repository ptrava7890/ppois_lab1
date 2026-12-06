#pragma once

#include "people.h"

namespace learn {

class Resource {
public:
    std::string id;
    std::string title;
    std::string locator;
    int availableFrom = 0;

    void validate() const;
    bool availableTo(const Student& student, int day) const;
};

class Video {
public:
    Resource resource;
    int seconds = 0;
    bool captions = false;
    bool transcript = false;

    int watchSeconds(const Accessibility& settings, int preferredSpeed) const;
    bool releasedTo(const Student& student, int day) const;
};

class Reading {
public:
    Resource resource;
    int words = 0;
    int reviewMinutes = 0;

    int estimatedMinutes(int wordsPerMinute) const;
    bool fits(const StudyWindow& window, int wordsPerMinute) const;
};

class Lesson {
public:
    std::string id;
    std::string title;
    std::vector<Video> videos;
    std::vector<Reading> readings;

    void validate() const;
    bool availableTo(const Student& student, int day) const;
};

class Module {
public:
    std::string id;
    std::string title;
    std::vector<Lesson> lessons;

    void append(const Lesson& lesson);
    bool opensAfter(const std::set<std::string>& completed, std::string_view lessonId) const;
};

class Course {
public:
    std::string id;
    std::string title;
    Topic topic;
    Instructor instructor;
    Prerequisite prerequisite;
    std::vector<Module> modules;
    bool published = false;

    void publish();
    bool permits(const Student& student) const;
    const Lesson& findLesson(std::string_view lessonId) const;
    int lessonCount() const;
};

class CourseCatalog {
public:
    void add(Course course);
    const Course& find(std::string_view id) const;
    std::vector<std::string> discover(const Student& student, const std::string& query) const;

private:
    std::map<std::string, Course> courses_;
};

class Cohort {
public:
    std::string id;
    std::string courseId;
    int opens = 0;
    int closes = 0;
    int capacity = 0;

    void verifyRegistration(const Course& course, int day) const;
    bool hasSeat(int enrolled) const;
};

class Enrollment {
public:
    std::string studentId;
    std::string courseId;
    std::string cohortId;
    int joined = 0;
    bool withdrawn = false;

    bool allows(const Student& student, const Course& course, int day) const;
    void withdraw(const Student& student);
};

class Waitlist {
public:
    std::string cohortId;
    std::vector<std::string> students;

    void join(const Student& student, const Cohort& cohort);
    bool hasPriority(const Student& student) const;
    void accept(const Student& student);
};

class EnrollmentDesk {
public:
    int occupied(const Cohort& cohort) const;
    Enrollment admit(const Course& course, const Cohort& cohort, const Student& student, int day, Waitlist& queue);
    void drop(const Student& student, const Cohort& cohort);
    const Enrollment& current(const Student& student, const Course& course) const;

private:
    std::vector<Enrollment> records_;
};

} // namespace learn
