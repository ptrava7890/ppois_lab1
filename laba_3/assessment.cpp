#include "assessment.h"

namespace learn {

void Grade::validate() const {
    require<GradingError>(!studentId.empty() && !courseId.empty() && !activityId.empty() &&
        percent >= 0 && percent <= 100 && awarded >= 0, "Invalid grade");
}

bool Grade::matches(const Enrollment& record, std::string_view activity) const {
    return record.studentId == studentId && record.courseId == courseId && activityId == activity;
}

void Question::validate() const {
    require<ValidationError>(!id.empty() && !prompt.empty() && options.size() >= 2 &&
        correct < options.size() && weight > 0 && weight <= 100, "Invalid question");
    std::set<std::string> unique(options.begin(), options.end());
    require<ValidationError>(unique.size() == options.size() && unique.count("") == 0, "Question options must be distinct");
}

int Question::score(std::size_t choice) const {
    require<AttemptError>(choice < options.size(), "Answer is outside the options");
    return choice == correct ? weight : 0;
}

void AnswerSheet::answer(const Question& question, std::size_t choice) {
    question.score(choice);
    answers.insert_or_assign(question.id, choice);
}

int AnswerSheet::scoreFor(const Question& question) const {
    const auto match = answers.find(question.id);
    return match == answers.end() ? 0 : question.score(match->second);
}

bool QuizResult::passed() const {
    return possible > 0 && grade.percent >= passingPercent;
}

bool QuizResult::improves(const QuizResult& earlier) const {
    return grade.studentId == earlier.grade.studentId && grade.courseId == earlier.grade.courseId &&
        grade.activityId == earlier.grade.activityId && grade.percent > earlier.grade.percent;
}

int RetakePolicy::next(const AnswerSheet& sheet, const std::string& courseId, const std::vector<QuizResult>& history) const {
    require<AttemptError>(maximum >= 1 && cooldown >= 0, "Invalid retake policy");
    int used = 0;
    for (const auto& result : history) {
        if (result.grade.studentId == sheet.studentId && result.grade.activityId == sheet.quizId &&
            result.grade.courseId == courseId) {
            require<AttemptError>(afterPass || !result.passed(), "Quiz already passed");
            require<AttemptError>(sheet.submittedOn >= result.grade.awarded &&
                static_cast<std::int64_t>(sheet.submittedOn) - result.grade.awarded >= cooldown,
                "Retake cooldown has not elapsed");
            require<AttemptError>(used < maximum, "No attempts left");
            ++used;
        }
    }
    require<AttemptError>(used < maximum, "No attempts left");
    return used + 1;
}

int RetakePolicy::nextDay(const QuizResult& previous) const {
    require<AttemptError>(cooldown >= 0 && previous.grade.awarded >= 0 &&
        previous.grade.awarded <= 2147483647 - cooldown, "Invalid retake date");
    return previous.grade.awarded + cooldown;
}

void Quiz::add(const Question& question) {
    question.validate();
    require<DuplicateError>(std::none_of(questions.begin(), questions.end(), [&](const Question& item) { return item.id == question.id; }), "Duplicate quiz question");
    questions.push_back(question);
}

QuizResult Quiz::assess(const AnswerSheet& sheet, const Enrollment& record, const std::vector<QuizResult>& history) const {
    require<AccessError>(sheet.quizId == id && record.courseId == courseId &&
        sheet.studentId == record.studentId && !record.withdrawn && sheet.submittedOn >= record.joined, "Quiz is outside this enrollment");
    require<DeadlineError>(opens <= sheet.submittedOn && sheet.submittedOn <= closes, "Quiz is closed");
    require<AttemptError>(!questions.empty() && questions.size() <= 10000 &&
        passingPercent >= 0 && passingPercent <= 100, "Invalid quiz");
    const int attempt = retakes.next(sheet, courseId, history);
    int earned = 0;
    int possible = 0;
    std::size_t knownAnswers = 0;
    for (const auto& question : questions) {
        question.validate();
        possible += question.weight;
        earned += sheet.scoreFor(question);
        knownAnswers += sheet.answers.count(question.id);
    }
    require<AttemptError>(knownAnswers == sheet.answers.size(), "Answer refers to an unknown question");
    return {{sheet.studentId, courseId, id, earned * 100 / possible, sheet.submittedOn}, attempt, earned, possible, passingPercent};
}

void RubricCriterion::check(int points) const {
    require<GradingError>(!id.empty() && !description.empty() && maximum > 0 && maximum <= 100 &&
        points >= 0 && points <= maximum, "Invalid rubric score");
}

int RubricCriterion::lost(int points) const {
    check(points);
    return maximum - points;
}

void Rubric::add(const RubricCriterion& criterion) {
    criterion.check(0);
    require<DuplicateError>(std::none_of(criteria.begin(), criteria.end(), [&](const RubricCriterion& current) { return current.id == criterion.id; }), "Duplicate rubric criterion");
    criteria.push_back(criterion);
}

int Rubric::evaluate(const std::map<std::string, int>& scores) const {
    require<GradingError>(!criteria.empty() && criteria.size() <= 10000 && scores.size() == criteria.size(), "Incomplete rubric scoring");
    int points = 0;
    int possible = 0;
    for (const auto& criterion : criteria) {
        const auto item = scores.find(criterion.id);
        require<GradingError>(item != scores.end(), "Missing criterion score");
        points += criterion.maximum - criterion.lost(item->second);
        possible += criterion.maximum;
    }
    return points * 100 / possible;
}

void Submission::revise(const std::string& content, int day, int dueDay) {
    require<GradingError>(!graded, "Graded work cannot be revised");
    require<DeadlineError>(day >= submittedOn && day <= dueDay, "Revision deadline passed");
    require<ValidationError>(!content.empty(), "Submission cannot be empty");
    text = content;
    submittedOn = day;
}

bool Submission::onTime(int from, int until) const {
    return !text.empty() && from <= submittedOn && submittedOn <= until;
}

Submission Assignment::accept(const Enrollment& record, std::string text, int day) const {
    require<AccessError>(record.courseId == courseId && !record.withdrawn, "Assignment is outside this enrollment");
    Submission result{id, record.studentId, std::move(text), day};
    require<DeadlineError>(result.onTime(record.joined, dueDay), "Submission is empty or outside its deadline");
    return result;
}

Grade Assignment::grade(Submission& submission, const Course& course, const Instructor& teacher, const std::map<std::string, int>& scores, int day) const {
    require<AccessError>(course.id == courseId && course.instructor.id == teacher.id &&
        teacher.canTeach(course.topic.code), "Only the course instructor can grade work");
    require<GradingError>(submission.assignmentId == id && !submission.graded &&
        submission.onTime(0, dueDay) && day >= submission.submittedOn, "Submission cannot be graded");
    Grade result{submission.studentId, courseId, id, rubric.evaluate(scores), day};
    result.validate();
    submission.graded = true;
    return result;
}

void Gradebook::record(const Grade& grade) {
    grade.validate();
    const auto existing = std::find_if(entries_.begin(), entries_.end(), [&](const Grade& item) {
        return item.studentId == grade.studentId && item.courseId == grade.courseId && item.activityId == grade.activityId;
    });
    if (existing == entries_.end()) {
        entries_.push_back(grade);
    } else if (existing->percent < grade.percent) {
        *existing = grade;
    }
}

int Gradebook::average(const Enrollment& record) const {
    std::int64_t sum = 0;
    int count = 0;
    for (const auto& grade : entries_) {
        if (grade.studentId == record.studentId && grade.courseId == record.courseId) {
            sum += grade.percent;
            ++count;
        }
    }
    return count == 0 ? 0 : static_cast<int>(sum / count);
}

bool Gradebook::qualifies(const Enrollment& record, const std::set<std::string>& required, int minimum, int through) const {
    return minimum >= 0 && minimum <= 100 && std::all_of(required.begin(), required.end(), [&](const std::string& activity) {
        return std::any_of(entries_.begin(), entries_.end(), [&](const Grade& grade) {
            return grade.matches(record, activity) && grade.percent >= minimum && grade.awarded <= through;
        });
    });
}

} // namespace learn
