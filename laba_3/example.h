#pragma once

#include "community.h"

namespace learn::example {

inline Student student() {
    return {"S1", {"Alex", "alex@example.test", "en", true}, {}};
}

inline Instructor instructor() {
    Instructor result{"T1", {"Taylor", "taylor@example.test", "en", true}, {"CPP"}};
    result.verify();
    return result;
}

inline Course course() {
    Course result{"CPP101", "C++ Fundamentals", {"CPP", "C++", {"programming"}}, instructor(), {}, {}};
    Module unit{"M1", "Start writing C++", {}};
    unit.append({"L1", "Types and variables", {{{"V1", "Types", "media/types.mp4", 1}, 600, true, true}}, {}});
    unit.append({"L2", "Functions", {}, {{{"R1", "Writing functions", "docs/functions.md", 1}, 800, 3}}});
    result.modules.push_back(std::move(unit));
    return result;
}

inline Cohort cohort() { return {"GROUP1", "CPP101", 1, 10, 2}; }

inline Quiz quiz() {
    Quiz result{"Q1", "CPP101", 1, 12, 60, {2, 1, false}, {}};
    result.add({"Q1A", "Which type stores an integer?", {"int", "double", "bool"}, 0, 40});
    result.add({"Q1B", "Which type represents true or false?", {"int", "bool", "double"}, 1, 60});
    return result;
}

inline AnswerSheet answers(const Quiz& quiz, int day = 3) {
    AnswerSheet sheet{"S1", quiz.id, day, {}};
    sheet.answer(quiz.questions[0], 0);
    sheet.answer(quiz.questions[1], 1);
    return sheet;
}

inline Assignment assignment() {
    Rubric criteria{"C++ solution", {}};
    criteria.add({"logic", "Correctness", 60});
    criteria.add({"style", "Readability", 40});
    return {"A1", "CPP101", "Write an absolute-value function", 10, std::move(criteria)};
}

inline CompletionRule completion() { return {100, 60, {"Q1", "A1"}}; }

inline StudySession session(std::string lesson, int day, int from = 600) {
    return {"S1", "CPP101", std::move(lesson), {day, from, from + 10}};
}

} // namespace learn::example
