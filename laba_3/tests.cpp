#include "example.h"

#include <iostream>
#include <iterator>

namespace {

using namespace learn;

void check(bool pass, const char* message) {
    if (!pass) {
        throw std::runtime_error(message);
    }
}

template <typename Error, typename Action>
void rejects(Action action) {
    try {
        action();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected a domain error");
}

void profileAndSkills() {
    auto learner = example::student();
    learner.profile.email = "invalid address";
    rejects<ValidationError>([&] { learner.validate(); });
    learner.earn({"cpp", 3, 5});
    learner.earn({"cpp", 1, 6});
    check(learner.skills.meets({"cpp", 3, 0}) && learner.skills.countSince(6) == 0, "Skill was downgraded");
}

void publicationAndSearch() {
    CourseCatalog catalog;
    auto course = example::course();
    course.instructor.verified = false;
    rejects<AccessError>([&] { catalog.add(course); });
    catalog.add(example::course());
    rejects<DuplicateError>([&] { catalog.add(example::course()); });
    rejects<NotFoundError>([&] { catalog.find("missing"); });
    check(catalog.discover(example::student(), "programming") == std::vector<std::string>{"CPP101"}, "Search failed");
}

void capacityQueueAndWithdrawal() {
    LearningPlatform platform;
    platform.publish(example::course());
    auto cohort = example::cohort();
    cohort.capacity = 1;
    auto learner = example::student();
    auto next = learner;
    next.id = "S2";
    Waitlist queue{cohort.id, {}};
    rejects<EnrollmentError>([&] { platform.enroll(learner, cohort, 11, queue); });
    platform.enroll(learner, cohort, 1, queue);
    queue.join(next, cohort);
    rejects<CapacityError>([&] { platform.enroll(next, cohort, 1, queue); });
    check(queue.students.size() == 1, "Failed registration removed waitlist priority");
    platform.withdraw(learner, cohort);
    platform.enroll(next, cohort, 2, queue);
    check(queue.students.empty(), "Waitlist was not cleared");
    rejects<AccessError>([&] { platform.finish(learner, example::session("L1", 2)); });
}

void accessibilityAndCalendar() {
    auto course = example::course();
    const auto& video = course.modules.front().lessons.front().videos.front();
    check(video.watchSeconds({true, true, 200}, 150) == 400, "Playback time incorrect");
    StudyCalendar calendar{"S1", {}, 30};
    calendar.block({1, 100, 120});
    rejects<ScheduleError>([&] { calendar.block({1, 119, 125}); });
    rejects<ScheduleError>([&] { calendar.block({1, 130, 141}); });
    check(calendar.booked(1) == 20, "Failed booking changed the calendar");
}

void lessonOrderingAndProgress() {
    LearningPlatform platform;
    platform.publish(example::course());
    const auto student = example::student();
    const auto cohort = example::cohort();
    Waitlist queue{cohort.id, {}};
    const auto enrolled = platform.enroll(student, cohort, 1, queue);
    const Course& course = platform.catalog().find(cohort.courseId);
    rejects<ProgressError>([&] { platform.finish(student, example::session("L2", 2)); });
    platform.finish(student, example::session("L1", 2));
    check(platform.progress().percent(course, enrolled) == 50, "First lesson did not advance progress");
    rejects<ScheduleError>([&] { platform.finish(student, example::session("L2", 2, 605)); });
    platform.finish(student, example::session("L2", 2, 610));
    check(platform.progress().percent(course, enrolled) == 100, "Course progress incorrect");
}

void quizAttempts() {
    Quiz quiz = example::quiz();
    Enrollment enrollment{"S1", "CPP101", "GROUP1", 1};
    auto sheet = example::answers(quiz);
    sheet.answer(quiz.questions[1], 0);
    const auto first = quiz.assess(sheet, enrollment, {});
    check(first.grade.percent == 40 && !first.passed(), "Quiz weights incorrect");
    const auto sameDay = example::answers(quiz);
    rejects<AttemptError>([&] { quiz.assess(sameDay, enrollment, {first}); });
    const auto passed = quiz.assess(example::answers(quiz, 4), enrollment, {first});
    check(passed.attempt == 2 && passed.passed() && passed.improves(first), "Retry failed");
    rejects<AttemptError>([&] { quiz.assess(example::answers(quiz, 5), enrollment, {first, passed}); });
}

void assignmentsAndRubrics() {
    auto course = example::course();
    auto assignment = example::assignment();
    Enrollment enrollment{"S1", "CPP101", "GROUP1", 1};
    rejects<DeadlineError>([&] { assignment.accept(enrollment, "solution", 11); });
    auto submission = assignment.accept(enrollment, "solution", 9);
    rejects<GradingError>([&] { assignment.grade(submission, course, course.instructor, {{"logic", 54}}, 10); });
    check(!submission.graded, "Rejected score closed the submission");
    check(assignment.grade(submission, course, course.instructor, {{"logic", 54}, {"style", 36}}, 10).percent == 90, "Rubric score incorrect");
    rejects<GradingError>([&] { submission.revise("updated", 10, 10); });
}

void completionAndCertification() {
    LearningPlatform platform;
    platform.publish(example::course());
    const auto student = example::student();
    const auto cohort = example::cohort();
    Waitlist queue{cohort.id, {}};
    const auto record = platform.enroll(student, cohort, 1, queue);
    const auto& course = platform.catalog().find(cohort.courseId);
    const auto rule = example::completion();
    rejects<CertificateError>([&] { platform.certify(student, course.id, rule, 2); });
    platform.finish(student, example::session("L1", 2));
    platform.finish(student, example::session("L2", 3));
    rejects<CertificateError>([&] { platform.certify(student, course.id, rule, 3); });
    const auto quiz = example::quiz();
    platform.submit(student, quiz, example::answers(quiz));
    const auto task = example::assignment();
    auto work = platform.submit(student, task, "finished work", 3);
    const auto grade = platform.grade(task, work, course.instructor, {{"logic", 54}, {"style", 36}}, 4);
    check(grade.percent == 90 && platform.grades().average(record) == 95, "Course grade incorrect");
    rejects<CertificateError>([&] { platform.certify(student, course.id, rule, 3); });
    check(platform.certify(student, course.id, rule, 4).validFor(student, course, 4), "Certificate missing");
    rejects<DuplicateError>([&] { platform.certify(student, course.id, rule, 4); });
}

void forumAndInbox() {
    auto course = example::course();
    course.publish();
    const auto student = example::student();
    const Enrollment record{student.id, course.id, "GROUP1", 1};
    Forum forum;
    auto& thread = forum.open(course, course.instructor, "F1", "Functions");
    thread.reply(course, record, student, {"P1", student.id, "Question", 2});
    thread.posts.front().moderate(course, course.instructor);
    check(thread.visibleCount() == 0, "Moderated message still visible");
    thread.close(course, course.instructor);
    rejects<DiscussionError>([&] { thread.reply(course, record, student, {"P2", student.id, "Reply", 2}); });
    Inbox inbox;
    Announcement announcement{"N1", course.id, course.instructor.id, "Exam opens tomorrow", 3};
    rejects<AccessError>([&] { inbox.deliver(announcement, course, course.instructor, record, student, 2); });
    inbox.deliver(announcement, course, course.instructor, record, student, 3);
    check(inbox.unread(student, 3) == 1, "Missing notification");
    inbox.read("N1", student, 3);
    check(inbox.unread(student, 3) == 0, "Read marker lost");
}

void liveClassAndMentoring() {
    auto course = example::course();
    course.publish();
    const auto student = example::student();
    const Enrollment enrollment{student.id, course.id, "GROUP1", 1};
    LiveClass meeting{"LIVE", course.id, {3, 600, 660}, 1, {}};
    meeting.reserve(course, enrollment, student, 2);
    Attendance attendance{student.id, meeting.id, 610, 660};
    check(attendance.qualifies(meeting, student, 80) && !attendance.qualifies(meeting, student, 90), "Attendance threshold incorrect");
    StudyCalendar calendar{student.id, {}, 120};
    MentorAppointment mentoring{student.id, course.instructor.id, "CPP", {3, 650, 680}};
    mentoring.confirm(student, course.instructor, calendar);
    check(mentoring.clashesWith(meeting, student), "Consultation overlap not detected");
}

} // namespace

int main() {
    const std::pair<const char*, void (*)()> tests[]{
        {"profile and skills", profileAndSkills}, {"publication and search", publicationAndSearch},
        {"capacity, queue and withdrawal", capacityQueueAndWithdrawal}, {"accessibility and calendar", accessibilityAndCalendar},
        {"lesson ordering and progress", lessonOrderingAndProgress}, {"quiz attempts", quizAttempts},
        {"assignments and rubrics", assignmentsAndRubrics}, {"completion and certification", completionAndCertification},
        {"forum and inbox", forumAndInbox}, {"live class and mentoring", liveClassAndMentoring}
    };
    for (const auto& [name, run] : tests) {
        try {
            run();
            std::cout << "OK: " << name << '\n';
        } catch (const std::exception& error) {
            std::cerr << "FAIL: " << name << ": " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << std::size(tests) << " scenarios passed\n";
}
