#include "catalog.h"

namespace learn {

void Resource::validate() const {
    require<ValidationError>(!id.empty() && !title.empty() && !locator.empty() && availableFrom >= 0, "Invalid course resource");
}

bool Resource::availableTo(const Student& student, int day) const {
    return student.active && day >= availableFrom;
}

int Video::watchSeconds(const Accessibility& settings, int preferredSpeed) const {
    const int speed = settings.chooseSpeed(preferredSpeed);
    require<AccessError>(settings.allows(captions, transcript, speed), "Video does not meet accessibility preferences");
    require<ValidationError>(seconds > 0 && seconds <= 86400, "Invalid video duration");
    return (seconds * 100 + speed - 1) / speed;
}

bool Video::releasedTo(const Student& student, int day) const {
    return seconds > 0 && resource.availableTo(student, day);
}

int Reading::estimatedMinutes(int wordsPerMinute) const {
    require<ValidationError>(words > 0 && words <= 1000000 && reviewMinutes >= 0 &&
        reviewMinutes <= 1440 && wordsPerMinute > 0 && wordsPerMinute <= 5000, "Invalid reading workload");
    return (words + wordsPerMinute - 1) / wordsPerMinute + reviewMinutes;
}

bool Reading::fits(const StudyWindow& window, int wordsPerMinute) const {
    window.validate();
    return window.day >= resource.availableFrom && window.fits(estimatedMinutes(wordsPerMinute));
}

void Lesson::validate() const {
    require<ValidationError>(!id.empty() && !title.empty() && (!videos.empty() || !readings.empty()), "Lesson needs content");
    std::set<std::string> ids;
    for (const auto& entry : videos) {
        entry.resource.validate();
        require<ValidationError>(entry.seconds > 0 && entry.seconds <= 86400, "Invalid video duration");
        require<DuplicateError>(ids.insert(entry.resource.id).second, "Duplicate lesson resource");
    }
    for (const auto& entry : readings) {
        entry.resource.validate();
        entry.estimatedMinutes(200);
        require<DuplicateError>(ids.insert(entry.resource.id).second, "Duplicate lesson resource");
    }
}

bool Lesson::availableTo(const Student& student, int day) const {
    return student.active &&
        (!videos.empty() || !readings.empty()) &&
        std::all_of(videos.begin(), videos.end(), [&](const Video& video) { return video.releasedTo(student, day); }) &&
        std::all_of(readings.begin(), readings.end(), [&](const Reading& text) { return text.resource.availableTo(student, day); });
}

void Module::append(const Lesson& lesson) {
    lesson.validate();
    require<DuplicateError>(std::none_of(lessons.begin(), lessons.end(), [&](const Lesson& item) { return item.id == lesson.id; }), "Duplicate lesson");
    lessons.push_back(lesson);
}

bool Module::opensAfter(const std::set<std::string>& completed, std::string_view lessonId) const {
    for (const auto& lesson : lessons) {
        if (lesson.id == lessonId) {
            return true;
        }
        if (completed.count(lesson.id) == 0) {
            return false;
        }
    }
    return false;
}

void Course::publish() {
    require<ValidationError>(!id.empty() && !title.empty() && !modules.empty(), "Course has no program");
    require<AccessError>(instructor.canTeach(topic.code), "Instructor cannot publish this topic");
    std::set<std::string> moduleIds;
    std::set<std::string> lessonIds;
    for (const auto& module : modules) {
        require<ValidationError>(!module.id.empty() && !module.title.empty() && !module.lessons.empty(), "Empty module");
        require<DuplicateError>(moduleIds.insert(module.id).second, "Duplicate module ID");
        for (const auto& lesson : module.lessons) {
            lesson.validate();
            require<DuplicateError>(lessonIds.insert(lesson.id).second, "Duplicate lesson ID across modules");
        }
    }
    published = true;
}

bool Course::permits(const Student& student) const {
    return published && student.active && prerequisite.metBy(student);
}

const Lesson& Course::findLesson(std::string_view lessonId) const {
    for (const auto& module : modules) {
        for (const auto& lesson : module.lessons) {
            if (lesson.id == lessonId) {
                return lesson;
            }
        }
    }
    throw NotFoundError("Lesson not found");
}

int Course::lessonCount() const {
    return std::accumulate(modules.begin(), modules.end(), 0, [](int sum, const Module& module) {
        return sum + static_cast<int>(module.lessons.size());
    });
}

void CourseCatalog::add(Course course) {
    course.publish();
    const auto id = course.id;
    require<DuplicateError>(courses_.emplace(id, std::move(course)).second, "Course already exists");
}

const Course& CourseCatalog::find(std::string_view id) const {
    const auto match = courses_.find(std::string(id));
    require<NotFoundError>(match != courses_.end(), "Course not found");
    return match->second;
}

std::vector<std::string> CourseCatalog::discover(const Student& student, const std::string& query) const {
    std::vector<std::string> result;
    for (const auto& [id, course] : courses_) {
        if (course.topic.matches(query) && course.permits(student)) {
            result.push_back(id);
        }
    }
    return result;
}

void Cohort::verifyRegistration(const Course& course, int day) const {
    require<EnrollmentError>(!id.empty() && courseId == course.id && opens >= 0 && opens <= closes &&
        opens <= day && day <= closes && capacity > 0, "Cohort registration is closed or invalid");
}

bool Cohort::hasSeat(int enrolled) const {
    return enrolled >= 0 && enrolled < capacity;
}

bool Enrollment::allows(const Student& student, const Course& course, int day) const {
    return !withdrawn && student.active && course.published && studentId == student.id && courseId == course.id && day >= joined;
}

void Enrollment::withdraw(const Student& student) {
    require<AccessError>(student.id == studentId, "Only the owner can withdraw");
    require<EnrollmentError>(!withdrawn, "Enrollment already withdrawn");
    withdrawn = true;
}

void Waitlist::join(const Student& student, const Cohort& cohort) {
    require<EnrollmentError>(student.active && cohort.id == cohortId, "Wrong waitlist");
    require<DuplicateError>(std::find(students.begin(), students.end(), student.id) == students.end(), "Already waiting");
    students.push_back(student.id);
}

bool Waitlist::hasPriority(const Student& student) const {
    return students.empty() || students.front() == student.id;
}

void Waitlist::accept(const Student& student) {
    require<EnrollmentError>(hasPriority(student), "Another student has priority");
    if (!students.empty()) {
        students.erase(students.begin());
    }
}

int EnrollmentDesk::occupied(const Cohort& cohort) const {
    return static_cast<int>(std::count_if(records_.begin(), records_.end(), [&](const Enrollment& record) {
        return record.cohortId == cohort.id && !record.withdrawn;
    }));
}

Enrollment EnrollmentDesk::admit(const Course& course, const Cohort& cohort, const Student& student, int day, Waitlist& queue) {
    student.validate();
    cohort.verifyRegistration(course, day);
    require<AccessError>(course.permits(student), "Course prerequisites are not met");
    require<EnrollmentError>(queue.cohortId == cohort.id && queue.hasPriority(student), "Waitlist priority applies");
    require<DuplicateError>(std::none_of(records_.begin(), records_.end(), [&](const Enrollment& entry) {
        return entry.studentId == student.id && entry.courseId == course.id && !entry.withdrawn;
    }), "Already enrolled in this course");
    require<CapacityError>(cohort.hasSeat(occupied(cohort)), "Cohort is full");
    Enrollment result{student.id, course.id, cohort.id, day};
    records_.push_back(result);
    queue.accept(student);
    return result;
}

void EnrollmentDesk::drop(const Student& student, const Cohort& cohort) {
    const auto entry = std::find_if(records_.begin(), records_.end(), [&](const Enrollment& record) {
        return record.studentId == student.id && record.cohortId == cohort.id && !record.withdrawn;
    });
    require<NotFoundError>(entry != records_.end(), "Active enrollment not found");
    entry->withdraw(student);
}

const Enrollment& EnrollmentDesk::current(const Student& student, const Course& course) const {
    const auto found = std::find_if(records_.begin(), records_.end(), [&](const Enrollment& item) {
        return item.studentId == student.id && item.courseId == course.id && !item.withdrawn;
    });
    require<AccessError>(found != records_.end(), "Student has no active enrollment");
    return *found;
}

} // namespace learn
