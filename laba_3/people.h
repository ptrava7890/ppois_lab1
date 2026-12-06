#pragma once

#include "common.h"

namespace learn {

class Profile {
public:
    std::string name;
    std::string email;
    std::string language = "ru";
    bool mailEnabled = true;

    void validate() const;
    void chooseLanguage(std::string locale);
    bool canReceive(std::string_view locale) const;
};

class Skill {
public:
    std::string code;
    int level = 0;
    int awardedOn = 0;

    void validate() const;
    bool satisfies(const Skill& requirement) const;
};

class SkillSet {
public:
    std::vector<Skill> mastered;

    void award(const Skill& skill);
    bool meets(const Skill& requirement) const;
    int countSince(int day) const;
};

class Student {
public:
    std::string id;
    Profile profile;
    SkillSet skills;
    bool active = true;

    void validate() const;
    void earn(const Skill& skill);
};

class Instructor {
public:
    std::string id;
    Profile profile;
    std::set<std::string> topics;
    bool verified = false;

    void verify();
    bool canTeach(std::string_view topic) const;
};

class Topic {
public:
    std::string code;
    std::string label;
    std::set<std::string> keywords;

    void index(std::string keyword);
    bool matches(const std::string& query) const;
};

class Prerequisite {
public:
    std::vector<Skill> required;
    std::string explanation;

    void add(const Skill& skill);
    bool metBy(const Student& student) const;
};

class Accessibility {
public:
    bool captions = false;
    bool transcript = false;
    int maximumVideoSpeedPercent = 200;

    bool allows(bool hasCaptions, bool hasTranscript, int speed) const;
    int chooseSpeed(int preferred) const;
};

class StudyWindow {
public:
    int day = 0;
    int from = 0;
    int until = 0;

    void validate() const;
    bool overlaps(const StudyWindow& other) const;
    bool fits(int minutes) const;
};

class StudyCalendar {
public:
    std::string ownerId;
    std::vector<StudyWindow> windows;
    int dailyLimit = 240;

    int booked(int day) const;
    void block(const StudyWindow& slot);
};

class LearningGoal {
public:
    std::string studentId;
    int targetMinutes = 0;
    int dueDay = 0;
    int completedMinutes = 0;

    void record(const StudyWindow& slot);
    bool reached(int day) const;
};

} // namespace learn
