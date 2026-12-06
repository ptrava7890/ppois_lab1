#pragma once

#include "progress.h"

namespace learn {

class Comment {
public:
    std::string id;
    std::string authorId;
    std::string text;
    int postedDay = 0;
    bool hidden = false;

    void edit(const Student& author, std::string replacement);
    void moderate(const Course& course, const Instructor& teacher);
};

class DiscussionThread {
public:
    std::string id;
    std::string courseId;
    std::string subject;
    bool closed = false;
    std::vector<Comment> posts;

    void reply(const Course& course, const Enrollment& record, const Student& author, const Comment& comment);
    void close(const Course& course, const Instructor& teacher);
    int visibleCount() const;
};

class Forum {
public:
    DiscussionThread& open(const Course& course, const Instructor& teacher, std::string id, std::string subject);
    std::vector<std::string> activeFor(const Course& course) const;

private:
    std::map<std::string, DiscussionThread> threads_;
};

class Announcement {
public:
    std::string id;
    std::string courseId;
    std::string authorId;
    std::string text;
    int releaseDay = 0;

    void verify(const Course& course, const Instructor& instructor) const;
    bool visibleTo(const Course& course, const Enrollment& enrollment, const Student& student, int day) const;
};

class Notification {
public:
    std::string id;
    std::string recipient;
    std::string text;
    int availableFrom = 0;
    bool read = false;

    bool visibleTo(const Student& student, int day) const;
    void acknowledge(const Student& student, int day);
};

class Inbox {
public:
    void deliver(const Announcement& item, const Course& course, const Instructor& instructor, const Enrollment& enrollment, const Student& student, int day);
    int unread(const Student& student, int day) const;
    void read(std::string_view id, const Student& student, int day);

private:
    std::vector<Notification> messages_;
};

class LiveClass {
public:
    std::string id;
    std::string courseId;
    StudyWindow slot;
    int capacity = 0;
    std::set<std::string> attendees;

    void reserve(const Course& course, const Enrollment& enrollment, const Student& student, int day);
    bool mayJoin(const Student& student, int day, int minute) const;
};

class Attendance {
public:
    std::string studentId;
    std::string classId;
    int entered = 0;
    int left = 0;

    int attended(const LiveClass& meeting, const Student& student) const;
    bool qualifies(const LiveClass& meeting, const Student& student, int minimumPercent) const;
};

class MentorAppointment {
public:
    std::string studentId;
    std::string mentorId;
    std::string topic;
    StudyWindow slot;
    bool confirmed = false;

    void confirm(const Student& student, const Instructor& instructor, StudyCalendar& calendar);
    bool clashesWith(const LiveClass& meeting, const Student& student) const;
};

class LearningPlatform {
public:
    void publish(const Course& course);
    Enrollment enroll(const Student& student, const Cohort& cohort, int day, Waitlist& queue);
    void withdraw(const Student& student, const Cohort& cohort);
    void finish(const Student& student, const StudySession& session);
    QuizResult submit(const Student& student, const Quiz& quiz, const AnswerSheet& sheet);
    Submission submit(const Student& student, const Assignment& assignment, std::string text, int day);
    Grade grade(const Assignment& assignment, Submission& submission, const Instructor& instructor, const std::map<std::string,int>& scores, int day);
    Certificate certify(const Student& student, std::string_view courseId, const CompletionRule& rule, int day);
    const CourseCatalog& catalog() const;
    const ProgressTracker& progress() const;
    const Gradebook& grades() const;

private:
    CourseCatalog catalog_;
    EnrollmentDesk enrollment_;
    ProgressTracker progress_;
    Gradebook grades_;
    CertificateRegister certificates_;
    std::vector<QuizResult> attempts_;
};

} // namespace learn
