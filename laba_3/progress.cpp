#include "progress.h"

namespace learn {

void LessonProgress::record(const StudyWindow& window) {
    window.validate();
    require<ProgressError>(window.day >= firstSeen && completedOn < 0 && spent >= 0 &&
        spent <= 2147483647 - (window.until - window.from), "Lesson progress cannot accept this interval");
    spent += window.until - window.from;
}

void LessonProgress::complete(int day) {
    require<ProgressError>(completedOn < 0 && day >= firstSeen && spent > 0, "Lesson cannot be marked complete");
    completedOn = day;
}

bool StudySession::belongsTo(const Enrollment& record, const Lesson& lesson) const {
    return studentId == record.studentId && courseId == record.courseId && lessonId == lesson.id &&
        !record.withdrawn && slot.day >= record.joined;
}

bool StudySession::overlaps(const StudySession& other) const {
    return studentId == other.studentId && slot.overlaps(other.slot);
}

std::set<std::string> ProgressTracker::completed(const Enrollment& record, int through) const {
    std::set<std::string> result;
    const auto found = records_.find({record.studentId, record.courseId});
    if (found != records_.end()) {
        for (const auto& [id, lesson] : found->second) {
            if (lesson.completedOn >= record.joined && lesson.completedOn <= through) {
                result.insert(id);
            }
        }
    }
    return result;
}

void ProgressTracker::finish(const Course& course, const Student& student, const Enrollment& record, const StudySession& session) {
    const Lesson& lesson = course.findLesson(session.lessonId);
    require<AccessError>(record.allows(student, course, session.slot.day) &&
        session.belongsTo(record, lesson) && lesson.availableTo(student, session.slot.day), "Lesson is unavailable");
    require<DuplicateError>(completed(record).count(lesson.id) == 0, "Lesson already completed");
    const auto done = completed(record, session.slot.day);
    bool ready = false;
    for (const auto& module : course.modules) {
        if (std::any_of(module.lessons.begin(), module.lessons.end(), [&](const Lesson& item) { return item.id == lesson.id; })) {
            ready = module.opensAfter(done, lesson.id);
            break;
        }
        require<ProgressError>(std::all_of(module.lessons.begin(), module.lessons.end(),
            [&](const Lesson& item) { return done.count(item.id) != 0; }), "Finish the previous module first");
    }
    require<ProgressError>(ready, "Finish earlier lessons");
    require<ScheduleError>(std::none_of(sessions_.begin(), sessions_.end(),
        [&](const StudySession& other) { return session.overlaps(other); }), "Study sessions overlap");
    LessonProgress progress{lesson.id, session.slot.day};
    progress.record(session.slot);
    progress.complete(session.slot.day);
    sessions_.push_back(session);
    try {
        records_[{record.studentId, record.courseId}].insert_or_assign(lesson.id, std::move(progress));
    } catch (...) {
        sessions_.pop_back();
        throw;
    }
}

int ProgressTracker::percent(const Course& course, const Enrollment& record, int through) const {
    require<ProgressError>(course.id == record.courseId, "Progress belongs to another course");
    const int total = course.lessonCount();
    return total == 0 ? 0 : static_cast<int>(completed(record, through).size() * 100 / static_cast<std::size_t>(total));
}

bool CompletionRule::satisfied(const Course& course, const Enrollment& record, const ProgressTracker& progress, const Gradebook& grades, int through) const {
    return !record.withdrawn && course.id == record.courseId && lessonsPercent > 0 && lessonsPercent <= 100 &&
        progress.percent(course, record, through) >= lessonsPercent && grades.qualifies(record, assessments, passingGrade, through);
}

int CompletionRule::missingPercent(const Course& course, const Enrollment& record, const ProgressTracker& progress) const {
    return std::max(0, lessonsPercent - progress.percent(course, record));
}

bool Certificate::validFor(const Student& student, const Course& course, int day) const {
    return !revoked && issuedDay <= day && studentId == student.id && courseId == course.id;
}

void Certificate::revoke(const Course& course, const Instructor& by) {
    require<AccessError>(courseId == course.id && by.id == course.instructor.id && by.canTeach(course.topic.code), "Only the course instructor may revoke");
    require<CertificateError>(!revoked, "Certificate already revoked");
    revoked = true;
}

Certificate CertificateRegister::issue(const Student& student, const Course& course, const Enrollment& record, const CompletionRule& rule, const ProgressTracker& progress, const Gradebook& grades, int day) {
    require<CertificateError>(record.allows(student, course, day) && rule.satisfied(course, record, progress, grades, day), "Completion requirements have not been met");
    require<DuplicateError>(std::none_of(certificates_.begin(), certificates_.end(), [&](const Certificate& item) {
        return item.studentId == student.id && item.courseId == course.id && !item.revoked;
    }), "Certificate already issued");
    Certificate result{"CERT-" + std::to_string(certificates_.size() + 1), student.id, course.id, day};
    certificates_.push_back(result);
    return result;
}

bool CertificateRegister::verify(std::string_view id, const Student& student, const Course& course, int day) const {
    return std::any_of(certificates_.begin(), certificates_.end(), [&](const Certificate& item) {
        return item.id == id && item.validFor(student, course, day);
    });
}

void CertificateRegister::revoke(std::string_view id, const Course& course, const Instructor& teacher) {
    const auto match = std::find_if(certificates_.begin(), certificates_.end(), [&](const Certificate& item) { return item.id == id; });
    require<NotFoundError>(match != certificates_.end(), "Certificate not found");
    match->revoke(course, teacher);
}

bool Badge::earnedBy(const Enrollment& record, const Gradebook& grades) const {
    return !code.empty() && !title.empty() && !record.withdrawn &&
        minimumAverage > 0 && minimumAverage <= 100 && grades.average(record) >= minimumAverage;
}

int Badge::pointsNeeded(const Enrollment& record, const Gradebook& grades) const {
    return std::max(0, minimumAverage - grades.average(record));
}

void LearningPath::append(const Course& course) {
    require<AccessError>(course.published, "Learning path requires a published course");
    require<DuplicateError>(std::find(courseIds.begin(), courseIds.end(), course.id) == courseIds.end(), "Course already in path");
    courseIds.push_back(course.id);
}

std::string LearningPath::next(const CourseCatalog& catalog, const Student& student, const std::set<std::string>& completedCourses) const {
    for (const auto& id : courseIds) {
        if (completedCourses.count(id) == 0) {
            return catalog.find(id).permits(student) ? id : std::string{};
        }
    }
    return {};
}

void CourseReview::validate(const Course& course, const Enrollment& record, const ProgressTracker& progress) const {
    require<AccessError>(courseId == course.id && record.courseId == courseId &&
        record.studentId == studentId && !record.withdrawn && progress.percent(course,record) > 0, "Only active learners may review a course");
    require<ValidationError>(stars >= 1 && stars <= 5 && !text.empty(), "Invalid course review");
}

void CourseReview::revise(const Student& student, int rating, std::string comment) {
    require<AccessError>(student.active && student.id == studentId, "Only the author may edit");
    require<ValidationError>(rating >= 1 && rating <= 5 && !comment.empty(), "Invalid course review");
    text = std::move(comment);
    stars = rating;
}

void CourseMetrics::collect(const CourseReview& review, const Course& course, const Enrollment& record, const ProgressTracker& progress) {
    require<ValidationError>(courseId == course.id, "Review belongs to another metric");
    review.validate(course,record,progress);
    ratings.insert_or_assign(review.studentId,review.stars);
}

double CourseMetrics::averageStars() const {
    const auto sum = std::accumulate(ratings.begin(), ratings.end(), 0.0, [](double current,const auto& entry) { return current + entry.second; });
    return ratings.empty() ? 0.0 : sum / static_cast<double>(ratings.size());
}

void CourseMetrics::graduate(const Course& course, const Student& student, const Certificate& certificate, int day) {
    require<CertificateError>(course.id == courseId && certificate.validFor(student,course,day), "Invalid completion evidence");
    graduates.insert(student.id);
}

} // namespace learn
