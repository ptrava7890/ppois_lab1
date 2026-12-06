#include "example.h"

#include <iostream>

int main() {
    using namespace learn;

    try {
        LearningPlatform platform;
        const auto student = example::student();
        platform.publish(example::course());
        const auto cohort = example::cohort();
        Waitlist queue{cohort.id, {}};
        const auto enrollment = platform.enroll(student, cohort, 1, queue);
        const Course& course = platform.catalog().find(cohort.courseId);
        std::cout << student.profile.name << " enrolled in " << course.title << '\n';

        platform.finish(student, example::session("L1", 2));
        platform.finish(student, example::session("L2", 3));
        std::cout << "Course progress: " << platform.progress().percent(course, enrollment) << "%\n";

        const auto quiz = example::quiz();
        const auto result = platform.submit(student, quiz, example::answers(quiz));
        std::cout << "Quiz: " << result.earned << '/' << result.possible << '\n';

        const auto assignment = example::assignment();
        auto submission = platform.submit(student, assignment, "int absValue(int x) { return x < 0 ? -x : x; }", 3);
        auto grade = platform.grade(assignment, submission, example::instructor(), {{"logic", 54}, {"style", 36}}, 4);
        std::cout << "Assignment: " << grade.percent << "%\n";

        Forum forum;
        auto& discussion = forum.open(course, course.instructor, "F1", "Functions");
        discussion.reply(course, enrollment, student, {"P1", student.id, "The exercise is complete.", 4});
        std::cout << "Discussion posts: " << discussion.visibleCount() << '\n';

        const auto certificate = platform.certify(student, course.id, example::completion(), 4);
        std::cout << "Average grade: " << platform.grades().average(enrollment)
                  << "%\nCertificate issued: " << certificate.id << '\n';
    } catch (const PlatformError& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
