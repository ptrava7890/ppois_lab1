#pragma once

#include "catalog.h"

namespace learn {

class Grade {
public:
    std::string studentId;
    std::string courseId;
    std::string activityId;
    int percent = 0;
    int awarded = 0;

    void validate() const;
    bool matches(const Enrollment& record, std::string_view activity) const;
};

class Question {
public:
    std::string id;
    std::string prompt;
    std::vector<std::string> options;
    std::size_t correct = 0;
    int weight = 1;

    void validate() const;
    int score(std::size_t choice) const;
};

class AnswerSheet {
public:
    std::string studentId;
    std::string quizId;
    int submittedOn = 0;
    std::map<std::string, std::size_t> answers;

    void answer(const Question& question, std::size_t choice);
    int scoreFor(const Question& question) const;
};

class QuizResult {
public:
    Grade grade;
    int attempt = 0;
    int earned = 0;
    int possible = 0;
    int passingPercent = 0;

    bool passed() const;
    bool improves(const QuizResult& earlier) const;
};

class RetakePolicy {
public:
    int maximum = 1;
    int cooldown = 0;
    bool afterPass = false;

    int next(const AnswerSheet& sheet, const std::string& courseId, const std::vector<QuizResult>& history) const;
    int nextDay(const QuizResult& previous) const;
};

class Quiz {
public:
    std::string id;
    std::string courseId;
    int opens = 0;
    int closes = 0;
    int passingPercent = 60;
    RetakePolicy retakes;
    std::vector<Question> questions;

    void add(const Question& question);
    QuizResult assess(const AnswerSheet& sheet, const Enrollment& record, const std::vector<QuizResult>& history) const;
};

class RubricCriterion {
public:
    std::string id;
    std::string description;
    int maximum = 0;

    void check(int points) const;
    int lost(int points) const;
};

class Rubric {
public:
    std::string title;
    std::vector<RubricCriterion> criteria;

    void add(const RubricCriterion& criterion);
    int evaluate(const std::map<std::string, int>& scores) const;
};

class Submission {
public:
    std::string assignmentId;
    std::string studentId;
    std::string text;
    int submittedOn = 0;
    bool graded = false;

    void revise(const std::string& content, int day, int dueDay);
    bool onTime(int from, int until) const;
};

class Assignment {
public:
    std::string id;
    std::string courseId;
    std::string title;
    int dueDay = 0;
    Rubric rubric;

    Submission accept(const Enrollment& record, std::string text, int day) const;
    Grade grade(Submission& submission, const Course& course, const Instructor& teacher, const std::map<std::string, int>& scores, int day) const;
};

class Gradebook {
public:
    void record(const Grade& grade);
    int average(const Enrollment& record) const;
    bool qualifies(const Enrollment& record, const std::set<std::string>& required, int minimum, int through) const;

private:
    std::vector<Grade> entries_;
};

} // namespace learn
