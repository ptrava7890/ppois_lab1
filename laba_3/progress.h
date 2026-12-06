#pragma once

#include "assessment.h"

namespace learn {

class LessonProgress {
public:
    std::string lessonId;
    int firstSeen = 0;
    int completedOn = -1;
    int spent = 0;

    void record(const StudyWindow& window);
    void complete(int day);
};

class StudySession {
public:
    std::string studentId;
    std::string courseId;
    std::string lessonId;
    StudyWindow slot;

    bool belongsTo(const Enrollment& record, const Lesson& lesson) const;
    bool overlaps(const StudySession& other) const;
};

class ProgressTracker {
public:
    std::set<std::string> completed(const Enrollment& record, int through = std::numeric_limits<int>::max()) const;
    void finish(const Course& course, const Student& student, const Enrollment& record, const StudySession& session);
    int percent(const Course& course, const Enrollment& record, int through = std::numeric_limits<int>::max()) const;

private:
    std::vector<StudySession> sessions_;
    std::map<std::pair<std::string, std::string>, std::map<std::string, LessonProgress>> records_;
};

class CompletionRule {
public:
    int lessonsPercent = 100;
    int passingGrade = 60;
    std::set<std::string> assessments;

    bool satisfied(const Course& course, const Enrollment& record, const ProgressTracker& progress, const Gradebook& grades, int through) const;
    int missingPercent(const Course& course, const Enrollment& record, const ProgressTracker& progress) const;
};

class Certificate {
public:
    std::string id;
    std::string studentId;
    std::string courseId;
    int issuedDay = 0;
    bool revoked = false;

    bool validFor(const Student& student, const Course& course, int day) const;
    void revoke(const Course& course, const Instructor& by);
};

class CertificateRegister {
public:
    Certificate issue(const Student& student, const Course& course, const Enrollment& record, const CompletionRule& rule, const ProgressTracker& progress, const Gradebook& grades, int day);
    bool verify(std::string_view id, const Student& student, const Course& course, int day) const;
    void revoke(std::string_view id, const Course& course, const Instructor& teacher);

private:
    std::vector<Certificate> certificates_;
};

class Badge {
public:
    std::string code;
    std::string title;
    int minimumAverage = 0;

    bool earnedBy(const Enrollment& record, const Gradebook& grades) const;
    int pointsNeeded(const Enrollment& record, const Gradebook& grades) const;
};

class LearningPath {
public:
    std::string id;
    std::string title;
    std::vector<std::string> courseIds;

    void append(const Course& course);
    std::string next(const CourseCatalog& catalog, const Student& student, const std::set<std::string>& completedCourses) const;
};

class CourseReview {
public:
    std::string courseId;
    std::string studentId;
    int stars = 0;
    std::string text;

    void validate(const Course& course, const Enrollment& record, const ProgressTracker& progress) const;
    void revise(const Student& student, int rating, std::string comment);
};

class CourseMetrics {
public:
    std::string courseId;
    std::map<std::string, int> ratings;
    std::set<std::string> graduates;

    void collect(const CourseReview& review, const Course& course, const Enrollment& record, const ProgressTracker& progress);
    double averageStars() const;
    void graduate(const Course& course, const Student& student, const Certificate& certificate, int day);
};

} // namespace learn
