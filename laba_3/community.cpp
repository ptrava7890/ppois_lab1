#include "community.h"

namespace learn {

void Comment::edit(const Student& author, std::string replacement) {
    require<AccessError>(author.active && author.id == authorId, "Only the author may edit");
    require<DiscussionError>(!hidden && !replacement.empty(), "Comment cannot be edited");
    text = std::move(replacement);
}

void Comment::moderate(const Course& course, const Instructor& teacher) {
    require<AccessError>(teacher.id == course.instructor.id && teacher.canTeach(course.topic.code), "Only course instructor may moderate");
    hidden = true;
}

void DiscussionThread::reply(const Course& course, const Enrollment& record, const Student& author, const Comment& comment) {
    require<AccessError>(course.id == courseId && record.allows(author,course,comment.postedDay) && comment.authorId == author.id, "Discussion requires course access");
    require<DiscussionError>(!closed && !comment.hidden && !comment.id.empty() && !comment.text.empty(), "Thread is closed or comment is invalid");
    require<DuplicateError>(std::none_of(posts.begin(), posts.end(), [&](const Comment& item) { return item.id == comment.id; }), "Duplicate comment");
    posts.push_back(comment);
}

void DiscussionThread::close(const Course& course, const Instructor& teacher) {
    require<AccessError>(course.id == courseId && teacher.id == course.instructor.id && teacher.canTeach(course.topic.code), "Only course instructor may close the discussion");
    closed = true;
}

int DiscussionThread::visibleCount() const {
    return static_cast<int>(std::count_if(posts.begin(),posts.end(),[](const Comment& item) { return !item.hidden; }));
}

DiscussionThread& Forum::open(const Course& course, const Instructor& teacher, std::string id, std::string subject) {
    require<AccessError>(course.published && teacher.id == course.instructor.id && teacher.canTeach(course.topic.code), "Only course instructor may open a discussion");
    require<DiscussionError>(!id.empty() && !subject.empty(), "Discussion needs an ID and subject");
    auto [item, inserted] = threads_.emplace(id, DiscussionThread{id, course.id, std::move(subject), false, {}});
    require<DuplicateError>(inserted, "Thread ID already exists");
    return item->second;
}

std::vector<std::string> Forum::activeFor(const Course& course) const {
    std::vector<std::string> result;
    for (const auto& [id, thread] : threads_) {
        if (thread.courseId == course.id && !thread.closed) {
            result.push_back(id);
        }
    }
    return result;
}

void Announcement::verify(const Course& course, const Instructor& instructor) const {
    require<AccessError>(course.published && course.id == courseId && instructor.id == authorId &&
        instructor.id == course.instructor.id && instructor.canTeach(course.topic.code), "Announcement requires course instructor");
    require<ValidationError>(!id.empty() && !text.empty() && releaseDay >= 0, "Invalid announcement");
}

bool Announcement::visibleTo(const Course& course, const Enrollment& enrollment, const Student& student, int day) const {
    return course.id == courseId && day >= releaseDay && enrollment.allows(student,course,day);
}

bool Notification::visibleTo(const Student& student, int day) const {
    return student.active && recipient == student.id && day >= availableFrom;
}

void Notification::acknowledge(const Student& student, int day) {
    require<AccessError>(visibleTo(student,day), "Notification is unavailable");
    read = true;
}

void Inbox::deliver(const Announcement& item, const Course& course, const Instructor& instructor, const Enrollment& enrollment, const Student& student, int day) {
    item.verify(course,instructor);
    require<AccessError>(item.visibleTo(course,enrollment,student,day), "Student cannot receive announcement");
    require<DuplicateError>(std::none_of(messages_.begin(), messages_.end(), [&](const Notification& n) {
        return n.id == item.id && n.recipient == student.id;
    }), "Announcement already delivered");
    messages_.push_back({item.id,student.id,item.text,item.releaseDay});
}

int Inbox::unread(const Student& student, int day) const {
    return static_cast<int>(std::count_if(messages_.begin(),messages_.end(), [&](const Notification& n) {
        return !n.read && n.visibleTo(student,day);
    }));
}

void Inbox::read(std::string_view id, const Student& student, int day) {
    const auto match=std::find_if(messages_.begin(),messages_.end(),[&](const Notification& n) { return n.id == id && n.recipient == student.id; });
    require<NotFoundError>(match != messages_.end(), "Notification not found");
    match->acknowledge(student,day);
}

void LiveClass::reserve(const Course& course, const Enrollment& enrollment, const Student& student, int day) {
    slot.validate();
    require<AccessError>(courseId == course.id && enrollment.allows(student,course,day), "Live class is outside this enrollment");
    require<ScheduleError>(day <= slot.day, "Live class has already taken place");
    require<DuplicateError>(attendees.count(student.id) == 0, "Seat already reserved");
    require<CapacityError>(capacity > 0 && attendees.size() < static_cast<std::size_t>(capacity), "Live class is full");
    attendees.insert(student.id);
}

bool LiveClass::mayJoin(const Student& student, int day, int minute) const {
    return student.active && attendees.count(student.id) != 0 && day == slot.day && slot.from <= minute && minute < slot.until;
}

int Attendance::attended(const LiveClass& meeting, const Student& student) const {
    meeting.slot.validate();
    require<ScheduleError>(student.id == studentId && meeting.id == classId &&
        meeting.mayJoin(student,meeting.slot.day,entered) && left > entered && left <= 1440, "Invalid attendance interval");
    return std::min(left,meeting.slot.until) - entered;
}

bool Attendance::qualifies(const LiveClass& meeting, const Student& student, int minimumPercent) const {
    require<ValidationError>(minimumPercent >= 1 && minimumPercent <= 100, "Invalid attendance threshold");
    return attended(meeting,student) * 100 >= (meeting.slot.until - meeting.slot.from) * minimumPercent;
}

void MentorAppointment::confirm(const Student& student, const Instructor& instructor, StudyCalendar& calendar) {
    require<AccessError>(!confirmed && student.active && student.id == studentId &&
        instructor.id == mentorId && instructor.canTeach(topic) && calendar.ownerId == student.id, "Consultation cannot be confirmed");
    calendar.block(slot);
    confirmed = true;
}

bool MentorAppointment::clashesWith(const LiveClass& meeting, const Student& student) const {
    return confirmed && student.id == studentId && meeting.attendees.count(student.id) != 0 && slot.overlaps(meeting.slot);
}

void LearningPlatform::publish(const Course& course) {
    catalog_.add(course);
}

Enrollment LearningPlatform::enroll(const Student& student, const Cohort& cohort, int day, Waitlist& queue) {
    return enrollment_.admit(catalog_.find(cohort.courseId),cohort,student,day,queue);
}

void LearningPlatform::withdraw(const Student& student, const Cohort& cohort) {
    enrollment_.drop(student,cohort);
}

void LearningPlatform::finish(const Student& student, const StudySession& session) {
    const auto& course = catalog_.find(session.courseId);
    progress_.finish(course,student,enrollment_.current(student,course),session);
}

QuizResult LearningPlatform::submit(const Student& student, const Quiz& quiz, const AnswerSheet& sheet) {
    const auto& course = catalog_.find(quiz.courseId);
    const auto& record = enrollment_.current(student,course);
    require<AccessError>(record.allows(student,course,sheet.submittedOn), "Quiz access denied");
    const auto result = quiz.assess(sheet,record,attempts_);
    attempts_.push_back(result);
    try {
        grades_.record(result.grade);
    } catch (...) {
        attempts_.pop_back();
        throw;
    }
    return result;
}

Submission LearningPlatform::submit(const Student& student, const Assignment& assignment, std::string text, int day) {
    const auto& course = catalog_.find(assignment.courseId);
    const auto& record = enrollment_.current(student,course);
    require<AccessError>(record.allows(student,course,day), "Assignment access denied");
    return assignment.accept(record,std::move(text),day);
}

Grade LearningPlatform::grade(const Assignment& assignment, Submission& submission, const Instructor& instructor, const std::map<std::string,int>& scores, int day) {
    const auto& course = catalog_.find(assignment.courseId);
    auto draft = submission;
    const auto result = assignment.grade(draft,course,instructor,scores,day);
    grades_.record(result);
    submission = std::move(draft);
    return result;
}

Certificate LearningPlatform::certify(const Student& student, std::string_view courseId, const CompletionRule& rule, int day) {
    const auto& course = catalog_.find(courseId);
    return certificates_.issue(student,course,enrollment_.current(student,course),rule,progress_,grades_,day);
}

const CourseCatalog& LearningPlatform::catalog() const {
    return catalog_;
}

const ProgressTracker& LearningPlatform::progress() const {
    return progress_;
}

const Gradebook& LearningPlatform::grades() const {
    return grades_;
}

} // namespace learn
