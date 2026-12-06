#include "people.h"

namespace learn {

void Profile::validate() const {
    const auto at = email.find('@');
    require<ValidationError>(!name.empty() && at != std::string::npos && at > 0 &&
        at + 1 < email.size() && email.find('@', at + 1) == std::string::npos &&
        email.find_first_of(" \t\r\n") == std::string::npos, "Invalid profile");
}

void Profile::chooseLanguage(std::string locale) {
    require<ValidationError>(locale == "ru" || locale == "en", "Unsupported language");
    language = std::move(locale);
}

bool Profile::canReceive(std::string_view locale) const {
    return mailEnabled && language == locale && !email.empty();
}

void Skill::validate() const {
    require<ValidationError>(!code.empty() && level >= 1 && level <= 5 && awardedOn >= 0, "Invalid skill");
}

bool Skill::satisfies(const Skill& requirement) const {
    return code == requirement.code && level >= requirement.level;
}

void SkillSet::award(const Skill& skill) {
    skill.validate();
    auto match = std::find_if(mastered.begin(), mastered.end(), [&](const Skill& entry) { return entry.code == skill.code; });
    if (match == mastered.end()) {
        mastered.push_back(skill);
    } else if (skill.level > match->level || (skill.level == match->level && skill.awardedOn > match->awardedOn)) {
        *match = skill;
    }
}

bool SkillSet::meets(const Skill& requirement) const {
    return std::any_of(mastered.begin(), mastered.end(), [&](const Skill& item) { return item.satisfies(requirement); });
}

int SkillSet::countSince(int day) const {
    return static_cast<int>(std::count_if(mastered.begin(), mastered.end(), [&](const Skill& item) { return item.awardedOn >= day; }));
}

void Student::validate() const {
    require<ValidationError>(!id.empty(), "Student ID is empty");
    profile.validate();
}

void Student::earn(const Skill& skill) {
    require<AccessError>(active, "Student account is suspended");
    skills.award(skill);
}

void Instructor::verify() {
    require<ValidationError>(!id.empty() && !topics.empty(), "Incomplete instructor profile");
    profile.validate();
    verified = true;
}

bool Instructor::canTeach(std::string_view topic) const {
    return verified && topics.count(std::string(topic)) != 0;
}

void Topic::index(std::string keyword) {
    require<ValidationError>(!keyword.empty(), "Empty topic keyword");
    require<DuplicateError>(keywords.insert(std::move(keyword)).second, "Duplicate topic keyword");
}

bool Topic::matches(const std::string& query) const {
    return !query.empty() && (code == query || label.find(query) != std::string::npos || keywords.count(query) != 0);
}

void Prerequisite::add(const Skill& skill) {
    skill.validate();
    require<DuplicateError>(std::none_of(required.begin(), required.end(), [&](const Skill& item) { return item.code == skill.code; }), "Duplicate prerequisite");
    required.push_back(skill);
}

bool Prerequisite::metBy(const Student& student) const {
    return std::all_of(required.begin(), required.end(), [&](const Skill& rule) { return student.skills.meets(rule); });
}

bool Accessibility::allows(bool hasCaptions, bool hasTranscript, int speed) const {
    return speed >= 50 && speed <= maximumVideoSpeedPercent &&
        (!captions || hasCaptions) && (!transcript || hasTranscript);
}

int Accessibility::chooseSpeed(int preferred) const {
    require<ValidationError>(maximumVideoSpeedPercent >= 50, "Invalid speed limit");
    return std::clamp(preferred, 50, maximumVideoSpeedPercent);
}

void StudyWindow::validate() const {
    require<ScheduleError>(day >= 0 && from >= 0 && from < until && until <= 1440, "Invalid study window");
}

bool StudyWindow::overlaps(const StudyWindow& other) const {
    return day == other.day && from < other.until && other.from < until;
}

bool StudyWindow::fits(int minutes) const {
    return minutes > 0 && minutes <= until - from;
}

int StudyCalendar::booked(int day) const {
    return std::accumulate(windows.begin(), windows.end(), 0, [&](int sum, const StudyWindow& slot) {
        return slot.day == day ? sum + slot.until - slot.from : sum;
    });
}

void StudyCalendar::block(const StudyWindow& slot) {
    slot.validate();
    require<ScheduleError>(!ownerId.empty() && dailyLimit > 0 &&
        booked(slot.day) <= dailyLimit - (slot.until - slot.from), "Study limit exceeded");
    require<ScheduleError>(std::none_of(windows.begin(), windows.end(), [&](const StudyWindow& item) { return item.overlaps(slot); }), "Time is already booked");
    windows.push_back(slot);
}

void LearningGoal::record(const StudyWindow& slot) {
    slot.validate();
    require<DeadlineError>(slot.day <= dueDay, "Study goal has expired");
    require<ValidationError>(targetMinutes > 0 && completedMinutes >= 0 && completedMinutes <= targetMinutes, "Invalid learning goal");
    completedMinutes += std::min(targetMinutes - completedMinutes, slot.until - slot.from);
}

bool LearningGoal::reached(int day) const {
    return day <= dueDay && targetMinutes > 0 && completedMinutes >= targetMinutes;
}

} // namespace learn
