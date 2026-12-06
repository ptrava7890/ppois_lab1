# Лабораторная работа № 3. Платформа онлайн обучения

Консольная модель платформы на C++17. Учащийся записывается на поток, изучает уроки по порядку, сдаёт тест и задание, участвует в обсуждении и получает сертификат.

## Соответствие ТЗ

| Показатель | Нужно | Реализовано |
| --- | ---: | ---: |
| Классы предметной области | 50 | 53 |
| Поля | 150 | 192 |
| Предметные поведения | 100 | 121 |
| Ассоциации | 30 | 143 |
| Специализированные исключения | 12 | 13 |

Поля учитываются по объявлению. В число поведений входят методы, отмеченные в описаниях как предметные. Чтение отдельной записи, функции примера и методы, которые только делегируют вызов, пропущены. Ассоциация считается один раз для каждой направленной пары классов, когда тип второго класса используется в поле или параметре метода первого, включая вложенные контейнеры. Возвращаемые типы, самоссылки и наследование в этом счёте пропущены.

## Сборка и запуск

В CLion открой папку с `CMakeLists.txt`. Цель `learning_demo` запускает пример прохождения курса. Цель `learning_tests` проверяет штатные сценарии и отказы.

```sh
cmake -S . -B build
cmake --build build
cd build
ctest --output-on-failure
```

Даты в модели заданы номерами учебных дней. Время в пределах суток хранится в минутах. В примере проходят два урока, тест даёт 100 баллов, практическое задание даёт 90%, средняя оценка составляет 95%, после чего выдаётся сертификат.

## Классы предметной области

### Пользователи и учебное время

Интерфейс в `people.h`, реализация в `people.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Profile` | 4 | 3 | — |
| `Skill` | 3 | 2 | — |
| `SkillSet` | 1 | 3 | `Skill` |
| `Student` | 4 | 2 | `Profile`, `Skill`, `SkillSet` |
| `Instructor` | 4 | 2 | `Profile` |
| `Topic` | 3 | 2 | — |
| `Prerequisite` | 2 | 2 | `Skill`, `Student` |
| `Accessibility` | 3 | 2 | — |
| `StudyWindow` | 3 | 3 | — |
| `StudyCalendar` | 3 | 2 | `StudyWindow` |
| `LearningGoal` | 4 | 2 | `StudyWindow` |

**`Profile`.** Контактные данные и настройки уведомлений.

- Поля — `std::string name`, `std::string email`, `std::string language = "ru"`, `bool mailEnabled = true`.
- `void validate() const` — Проверяет имя и структуру адреса.
- `void chooseLanguage(std::string locale)` — Выбирает язык из поддерживаемых.
- `bool canReceive(std::string_view locale) const` — Проверяет доступность рассылки на языке пользователя.

**`Skill`.** Компетенция учащегося и уровень.

- Поля — `std::string code`, `int level = 0`, `int awardedOn = 0`.
- `void validate() const` — Проверяет шкалу и дату.
- `bool satisfies(const Skill& requirement) const` — Сопоставляет код и минимальный уровень.

**`SkillSet`.** Набор подтверждённых компетенций.

- Поля — `std::vector<Skill> mastered`.
- `void award(const Skill& skill)` — Записывает новую компетенцию или обновляет уровень.
- `bool meets(const Skill& requirement) const` — Проверяет отдельное требование.
- `int countSince(int day) const` — Считает компетенции, полученные с заданного дня.

**`Student`.** Учётная запись учащегося.

- Поля — `std::string id`, `Profile profile`, `SkillSet skills`, `bool active = true`.
- `void validate() const` — Проверяет пригодность учётной записи.
- `void earn(const Skill& skill)` — Выдаёт компетенцию активному учащемуся.

**`Instructor`.** Профиль преподавателя и его специализации.

- Поля — `std::string id`, `Profile profile`, `std::set<std::string> topics`, `bool verified = false`.
- `void verify()` — Подтверждает заполненный профиль преподавателя.
- `bool canTeach(std::string_view topic) const` — Проверяет допуск к теме.

**`Topic`.** Категория каталога курсов.

- Поля — `std::string code`, `std::string label`, `std::set<std::string> keywords`.
- `void index(std::string keyword)` — Добавляет уникальное ключевое слово.
- `bool matches(const std::string& query) const` — Определяет соответствие поисковому запросу.

**`Prerequisite`.** Учебные условия доступа к курсу.

- Поля — `std::vector<Skill> required`, `std::string explanation`.
- `void add(const Skill& skill)` — Добавляет условие по компетенции.
- `bool metBy(const Student& student) const` — Проверяет все условия записи.

**`Accessibility`.** Потребности учащегося при просмотре материалов.

- Поля — `bool captions = false`, `bool transcript = false`, `int maximumVideoSpeedPercent = 200`.
- `bool allows(bool hasCaptions, bool hasTranscript, int speed) const` — Проверяет субтитры, расшифровку и допустимую скорость.
- `int chooseSpeed(int preferred) const` — Подбирает скорость по настройкам.

**`StudyWindow`.** Интервал занятий в учебном календаре.

- Поля — `int day = 0`, `int from = 0`, `int until = 0`.
- `void validate() const` — Проверяет границы интервала.
- `bool overlaps(const StudyWindow& other) const` — Определяет пересечение интервалов.
- `bool fits(int minutes) const` — Проверяет, помещается ли занятие.

**`StudyCalendar`.** Расписание доступного учебного времени.

- Поля — `std::string ownerId`, `std::vector<StudyWindow> windows`, `int dailyLimit = 240`.
- `int booked(int day) const` — Суммирует учебное время за день.
- `void block(const StudyWindow& slot)` — Бронирует время с проверкой конфликтов и лимита.

**`LearningGoal`.** Цель по объёму занятий к установленному сроку.

- Поля — `std::string studentId`, `int targetMinutes = 0`, `int dueDay = 0`, `int completedMinutes = 0`.
- `void record(const StudyWindow& slot)` — Засчитывает время до срока, в пределах цели.
- `bool reached(int day) const` — Проверяет выполнение цели к выбранному дню.

### Каталог и запись на курс

Интерфейс в `catalog.h`, реализация в `catalog.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Resource` | 4 | 2 | `Student` |
| `Video` | 4 | 2 | `Accessibility`, `Resource`, `Student` |
| `Reading` | 3 | 2 | `Resource`, `StudyWindow` |
| `Lesson` | 4 | 2 | `Reading`, `Student`, `Video` |
| `Module` | 3 | 2 | `Lesson` |
| `Course` | 7 | 3 | `Instructor`, `Module`, `Prerequisite`, `Student`, `Topic` |
| `CourseCatalog` | 1 | 2 | `Course`, `Student` |
| `Cohort` | 5 | 2 | `Course` |
| `Enrollment` | 5 | 2 | `Course`, `Student` |
| `Waitlist` | 2 | 3 | `Cohort`, `Student` |
| `EnrollmentDesk` | 1 | 3 | `Cohort`, `Course`, `Enrollment`, `Student`, `Waitlist` |

**`Resource`.** Материал урока с датой открытия.

- Поля — `std::string id`, `std::string title`, `std::string locator`, `int availableFrom = 0`.
- `void validate() const` — Проверяет метаданные публикации.
- `bool availableTo(const Student& student, int day) const` — Проверяет дату и состояние аккаунта.

**`Video`.** Видео с длительностью и поддержкой доступности.

- Поля — `Resource resource`, `int seconds = 0`, `bool captions = false`, `bool transcript = false`.
- `int watchSeconds(const Accessibility& settings, int preferredSpeed) const` — Оценивает длительность просмотра с учётом скорости и доступности.
- `bool releasedTo(const Student& student, int day) const` — Проверяет доступ к опубликованному видео.

**`Reading`.** Чтение с оценкой учебной нагрузки.

- Поля — `Resource resource`, `int words = 0`, `int reviewMinutes = 0`.
- `int estimatedMinutes(int wordsPerMinute) const` — Оценивает время чтения и повторения.
- `bool fits(const StudyWindow& window, int wordsPerMinute) const` — Сопоставляет чтение с расписанием.

**`Lesson`.** Урок и материалы для его изучения.

- Поля — `std::string id`, `std::string title`, `std::vector<Video> videos`, `std::vector<Reading> readings`.
- `void validate() const` — Проверяет материалы и уникальность идентификаторов.
- `bool availableTo(const Student& student, int day) const` — Открывает урок после публикации всех его материалов.

**`Module`.** Раздел курса с порядком уроков.

- Поля — `std::string id`, `std::string title`, `std::vector<Lesson> lessons`.
- `void append(const Lesson& lesson)` — Добавляет урок в раздел.
- `bool opensAfter(const std::set<std::string>& completed, std::string_view lessonId) const` — Проверяет выполнение предыдущих уроков раздела.

**`Course`.** Курс, преподаватель, программа и условия публикации.

- Поля — `std::string id`, `std::string title`, `Topic topic`, `Instructor instructor`, `Prerequisite prerequisite`, `std::vector<Module> modules`, `bool published = false`.
- `void publish()` — Проверяет программу и право преподавателя публиковать курс.
- `bool permits(const Student& student) const` — Проверяет условия записи учащегося.
- `const Lesson& findLesson(std::string_view lessonId) const` — Находит урок по идентификатору. Служебный метод.
- `int lessonCount() const` — Подсчитывает объём программы.

**`CourseCatalog`.** Каталог опубликованных курсов.

- Поля — `std::map<std::string, Course> courses_`.
- `void add(Course course)` — Публикует и регистрирует курс один раз.
- `const Course& find(std::string_view id) const` — Возвращает курс из каталога. Служебный метод.
- `std::vector<std::string> discover(const Student& student, const std::string& query) const` — Ищет доступные учащемуся курсы по теме.

**`Cohort`.** Учебный поток с окном записи и числом мест.

- Поля — `std::string id`, `std::string courseId`, `int opens = 0`, `int closes = 0`, `int capacity = 0`.
- `void verifyRegistration(const Course& course, int day) const` — Проверяет поток, курс и срок записи.
- `bool hasSeat(int enrolled) const` — Определяет наличие мест.

**`Enrollment`.** Факт записи учащегося на поток курса.

- Поля — `std::string studentId`, `std::string courseId`, `std::string cohortId`, `int joined = 0`, `bool withdrawn = false`.
- `bool allows(const Student& student, const Course& course, int day) const` — Проверяет действующий учебный доступ.
- `void withdraw(const Student& student)` — Отменяет запись владельцем.

**`Waitlist`.** Очередь учащихся на освобождающиеся места.

- Поля — `std::string cohortId`, `std::vector<std::string> students`.
- `void join(const Student& student, const Cohort& cohort)` — Ставит учащегося в очередь один раз.
- `bool hasPriority(const Student& student) const` — Проверяет приоритет первого ожидающего.
- `void accept(const Student& student)` — Снимает получившего место учащегося с очереди.

**`EnrollmentDesk`.** Запись по условиям курса и учёт заполненности.

- Поля — `std::vector<Enrollment> records_`.
- `int occupied(const Cohort& cohort) const` — Считает занятые места в потоке.
- `Enrollment admit(const Course& course, const Cohort& cohort, const Student& student, int day, Waitlist& queue)` — Проверяет право, очередь и места, затем записывает учащегося.
- `void drop(const Student& student, const Cohort& cohort)` — Освобождает место после отмены.
- `const Enrollment& current(const Student& student, const Course& course) const` — Находит действующую запись учащегося. Служебный метод.

### Тесты, задания и оценки

Интерфейс в `assessment.h`, реализация в `assessment.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Grade` | 5 | 2 | `Enrollment` |
| `Question` | 5 | 2 | — |
| `AnswerSheet` | 4 | 2 | `Question` |
| `QuizResult` | 5 | 2 | `Grade` |
| `RetakePolicy` | 3 | 2 | `AnswerSheet`, `QuizResult` |
| `Quiz` | 7 | 2 | `AnswerSheet`, `Enrollment`, `Question`, `QuizResult`, `RetakePolicy` |
| `RubricCriterion` | 3 | 2 | — |
| `Rubric` | 2 | 2 | `RubricCriterion` |
| `Submission` | 5 | 2 | — |
| `Assignment` | 5 | 2 | `Course`, `Enrollment`, `Instructor`, `Rubric`, `Submission` |
| `Gradebook` | 1 | 3 | `Enrollment`, `Grade` |

**`Grade`.** Оценка за учебную активность.

- Поля — `std::string studentId`, `std::string courseId`, `std::string activityId`, `int percent = 0`, `int awarded = 0`.
- `void validate() const` — Проверяет границы оценки и её принадлежность.
- `bool matches(const Enrollment& record, std::string_view activity) const` — Проверяет принадлежность оценки записи и активности.

**`Question`.** Вопрос с вариантами, весом и ключом ответа.

- Поля — `std::string id`, `std::string prompt`, `std::vector<std::string> options`, `std::size_t correct = 0`, `int weight = 1`.
- `void validate() const` — Проверяет варианты ответа и вес вопроса.
- `int score(std::size_t choice) const` — Начисляет баллы за правильный вариант.

**`AnswerSheet`.** Ответы одного учащегося на тест.

- Поля — `std::string studentId`, `std::string quizId`, `int submittedOn = 0`, `std::map<std::string, std::size_t> answers`.
- `void answer(const Question& question, std::size_t choice)` — Записывает или изменяет выбранный вариант.
- `int scoreFor(const Question& question) const` — Начисляет баллы за ответ с учётом пропусков.

**`QuizResult`.** Результат одной попытки теста.

- Поля — `Grade grade`, `int attempt = 0`, `int earned = 0`, `int possible = 0`, `int passingPercent = 0`.
- `bool passed() const` — Проверяет проходной балл.
- `bool improves(const QuizResult& earlier) const` — Проверяет улучшение результата по тому же тесту.

**`RetakePolicy`.** Лимит и интервал между попытками.

- Поля — `int maximum = 1`, `int cooldown = 0`, `bool afterPass = false`.
- `int next(const AnswerSheet& sheet, const std::string& courseId, const std::vector<QuizResult>& history) const` — Проверяет число попыток, интервал и возможность пересдачи.
- `int nextDay(const QuizResult& previous) const` — Рассчитывает ближайшую дату пересдачи.

**`Quiz`.** Тест по курсу с окном сдачи.

- Поля — `std::string id`, `std::string courseId`, `int opens = 0`, `int closes = 0`, `int passingPercent = 60`, `RetakePolicy retakes`, `std::vector<Question> questions`.
- `void add(const Question& question)` — Добавляет уникальный вопрос.
- `QuizResult assess(const AnswerSheet& sheet, const Enrollment& record, const std::vector<QuizResult>& history) const` — Проверяет сдачу и вычисляет баллы по каждому вопросу.

**`RubricCriterion`.** Критерий проверки задания.

- Поля — `std::string id`, `std::string description`, `int maximum = 0`.
- `void check(int points) const` — Проверяет допустимость балла.
- `int lost(int points) const` — Считает потерянные баллы по критерию.

**`Rubric`.** Набор критериев и их суммарный вес.

- Поля — `std::string title`, `std::vector<RubricCriterion> criteria`.
- `void add(const RubricCriterion& criterion)` — Добавляет уникальный критерий.
- `int evaluate(const std::map<std::string, int>& scores) const` — Переводит оценки по критериям в проценты.

**`Submission`.** Работа учащегося и состояние её проверки.

- Поля — `std::string assignmentId`, `std::string studentId`, `std::string text`, `int submittedOn = 0`, `bool graded = false`.
- `void revise(const std::string& content, int day, int dueDay)` — Изменяет работу до оценки и дедлайна.
- `bool onTime(int from, int until) const` — Проверяет, что работа была сдана вовремя.

**`Assignment`.** Задание, срок сдачи и критерии оценки.

- Поля — `std::string id`, `std::string courseId`, `std::string title`, `int dueDay = 0`, `Rubric rubric`.
- `Submission accept(const Enrollment& record, std::string text, int day) const` — Принимает работу записанного учащегося до дедлайна.
- `Grade grade(Submission& submission, const Course& course, const Instructor& teacher, const std::map<std::string, int>& scores, int day) const` — Оценивает работу по критериям и закрывает проверку.

**`Gradebook`.** Журнал лучших оценок по активностям.

- Поля — `std::vector<Grade> entries_`.
- `void record(const Grade& grade)` — Запоминает лучший балл за каждую активность.
- `int average(const Enrollment& record) const` — Считает средний балл по активностям курса.
- `bool qualifies(const Enrollment& record, const std::set<std::string>& required, int minimum, int through) const` — Проверяет проходные оценки по обязательным активностям к выбранному дню.

### Прогресс и сертификаты

Интерфейс в `progress.h`, реализация в `progress.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `LessonProgress` | 4 | 2 | `StudyWindow` |
| `StudySession` | 4 | 2 | `Enrollment`, `Lesson`, `StudyWindow` |
| `ProgressTracker` | 2 | 3 | `Course`, `Enrollment`, `LessonProgress`, `Student`, `StudySession` |
| `CompletionRule` | 3 | 2 | `Course`, `Enrollment`, `Gradebook`, `ProgressTracker` |
| `Certificate` | 5 | 2 | `Course`, `Instructor`, `Student` |
| `CertificateRegister` | 1 | 3 | `Certificate`, `CompletionRule`, `Course`, `Enrollment`, `Gradebook`, `Instructor`, `ProgressTracker`, `Student` |
| `Badge` | 3 | 2 | `Enrollment`, `Gradebook` |
| `LearningPath` | 3 | 2 | `Course`, `CourseCatalog`, `Student` |
| `CourseReview` | 4 | 2 | `Course`, `Enrollment`, `ProgressTracker`, `Student` |
| `CourseMetrics` | 3 | 3 | `Certificate`, `Course`, `CourseReview`, `Enrollment`, `ProgressTracker`, `Student` |

**`LessonProgress`.** Отметка об изучении урока.

- Поля — `std::string lessonId`, `int firstSeen = 0`, `int completedOn = -1`, `int spent = 0`.
- `void record(const StudyWindow& window)` — Добавляет время к открытому уроку.
- `void complete(int day)` — Закрывает урок после учебной сессии.

**`StudySession`.** Учебная сессия конкретного учащегося.

- Поля — `std::string studentId`, `std::string courseId`, `std::string lessonId`, `StudyWindow slot`.
- `bool belongsTo(const Enrollment& record, const Lesson& lesson) const` — Сопоставляет сессию с уроком и записью.
- `bool overlaps(const StudySession& other) const` — Выявляет повторный учёт одного времени.

**`ProgressTracker`.** Учёт сессий и последовательности прохождения.

- Поля — `std::vector<StudySession> sessions_`, `std::map<std::pair<std::string, std::string>, std::map<std::string, LessonProgress>> records_`.
- `std::set<std::string> completed(const Enrollment& record, int through = std::numeric_limits<int>::max()) const` — Формирует список уроков, завершённых к выбранному дню.
- `void finish(const Course& course, const Student& student, const Enrollment& record, const StudySession& session)` — Проверяет доступ и порядок, фиксирует завершение урока.
- `int percent(const Course& course, const Enrollment& record, int through = std::numeric_limits<int>::max()) const` — Вычисляет долю пройденных уроков к выбранному дню.

**`CompletionRule`.** Условия завершения курса и получения сертификата.

- Поля — `int lessonsPercent = 100`, `int passingGrade = 60`, `std::set<std::string> assessments`.
- `bool satisfied(const Course& course, const Enrollment& record, const ProgressTracker& progress, const Gradebook& grades, int through) const` — Проверяет уроки и баллы обязательных активностей к выбранному дню.
- `int missingPercent(const Course& course, const Enrollment& record, const ProgressTracker& progress) const` — Вычисляет недостающую долю прохождения.

**`Certificate`.** Документ о завершении курса.

- Поля — `std::string id`, `std::string studentId`, `std::string courseId`, `int issuedDay = 0`, `bool revoked = false`.
- `bool validFor(const Student& student, const Course& course, int day) const` — Проверяет владельца, курс и отзыв.
- `void revoke(const Course& course, const Instructor& by)` — Отзывает сертификат преподавателем курса.

**`CertificateRegister`.** Реестр выдачи и проверки сертификатов.

- Поля — `std::vector<Certificate> certificates_`.
- `Certificate issue(const Student& student, const Course& course, const Enrollment& record, const CompletionRule& rule, const ProgressTracker& progress, const Gradebook& grades, int day)` — Выдаёт один действующий сертификат при выполнении условий.
- `bool verify(std::string_view id, const Student& student, const Course& course, int day) const` — Проверяет сертификат по реестру.
- `void revoke(std::string_view id, const Course& course, const Instructor& teacher)` — Проводит отзыв через реестр.

**`Badge`.** Достижение за заданный средний балл.

- Поля — `std::string code`, `std::string title`, `int minimumAverage = 0`.
- `bool earnedBy(const Enrollment& record, const Gradebook& grades) const` — Проверяет получение достижения.
- `int pointsNeeded(const Enrollment& record, const Gradebook& grades) const` — Оценивает разрыв до достижения.

**`LearningPath`.** Последовательность курсов в учебной траектории.

- Поля — `std::string id`, `std::string title`, `std::vector<std::string> courseIds`.
- `void append(const Course& course)` — Добавляет опубликованный курс один раз.
- `std::string next(const CourseCatalog& catalog, const Student& student, const std::set<std::string>& completedCourses) const` — Находит первый доступный незавершённый курс.

**`CourseReview`.** Отзыв учащегося после прохождения части курса.

- Поля — `std::string courseId`, `std::string studentId`, `int stars = 0`, `std::string text`.
- `void validate(const Course& course, const Enrollment& record, const ProgressTracker& progress) const` — Проверяет право оставить отзыв и шкалу оценки.
- `void revise(const Student& student, int rating, std::string comment)` — Обновляет отзыв от имени автора.

**`CourseMetrics`.** Сводка оценок и активности потока.

- Поля — `std::string courseId`, `std::map<std::string, int> ratings`, `std::set<std::string> graduates`.
- `void collect(const CourseReview& review, const Course& course, const Enrollment& record, const ProgressTracker& progress)` — Записывает одну оценку курса на учащегося.
- `double averageStars() const` — Рассчитывает средний рейтинг.
- `void graduate(const Course& course, const Student& student, const Certificate& certificate, int day)` — Учитывает выпускника с действующим сертификатом.

### Общение и интерфейс платформы

Интерфейс в `community.h`, реализация в `community.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Comment` | 5 | 2 | `Course`, `Instructor`, `Student` |
| `DiscussionThread` | 5 | 3 | `Comment`, `Course`, `Enrollment`, `Instructor`, `Student` |
| `Forum` | 1 | 2 | `Course`, `DiscussionThread`, `Instructor` |
| `Announcement` | 5 | 2 | `Course`, `Enrollment`, `Instructor`, `Student` |
| `Notification` | 5 | 2 | `Student` |
| `Inbox` | 1 | 3 | `Announcement`, `Course`, `Enrollment`, `Instructor`, `Notification`, `Student` |
| `LiveClass` | 5 | 2 | `Course`, `Enrollment`, `Student`, `StudyWindow` |
| `Attendance` | 4 | 2 | `LiveClass`, `Student` |
| `MentorAppointment` | 5 | 2 | `Instructor`, `LiveClass`, `Student`, `StudyCalendar`, `StudyWindow` |
| `LearningPlatform` | 6 | 5 | `AnswerSheet`, `Assignment`, `CertificateRegister`, `Cohort`, `CompletionRule`, `Course`, `CourseCatalog`, `EnrollmentDesk`, `Gradebook`, `Instructor`, `ProgressTracker`, `Quiz`, `QuizResult`, `Student`, `StudySession`, `Submission`, `Waitlist` |

**`Comment`.** Сообщение в обсуждении курса.

- Поля — `std::string id`, `std::string authorId`, `std::string text`, `int postedDay = 0`, `bool hidden = false`.
- `void edit(const Student& author, std::string replacement)` — Обновляет сообщение от имени автора.
- `void moderate(const Course& course, const Instructor& teacher)` — Скрывает сообщение по решению преподавателя.

**`DiscussionThread`.** Ветка обсуждения курса с режимом закрытия.

- Поля — `std::string id`, `std::string courseId`, `std::string subject`, `bool closed = false`, `std::vector<Comment> posts`.
- `void reply(const Course& course, const Enrollment& record, const Student& author, const Comment& comment)` — Принимает ответы участников действующего курса.
- `void close(const Course& course, const Instructor& teacher)` — Закрывает ветку преподавателем.
- `int visibleCount() const` — Считает сообщения после модерации.

**`Forum`.** Список обсуждений курсов.

- Поля — `std::map<std::string, DiscussionThread> threads_`.
- `DiscussionThread& open(const Course& course, const Instructor& teacher, std::string id, std::string subject)` — Создаёт ветку курса от лица преподавателя.
- `std::vector<std::string> activeFor(const Course& course) const` — Отбирает открытые обсуждения курса.

**`Announcement`.** Объявление преподавателя для участников потока.

- Поля — `std::string id`, `std::string courseId`, `std::string authorId`, `std::string text`, `int releaseDay = 0`.
- `void verify(const Course& course, const Instructor& instructor) const` — Проверяет авторство и доступность объявления.
- `bool visibleTo(const Course& course, const Enrollment& enrollment, const Student& student, int day) const` — Проверяет доступ учащегося к опубликованному объявлению.

**`Notification`.** Уведомление в личном кабинете.

- Поля — `std::string id`, `std::string recipient`, `std::string text`, `int availableFrom = 0`, `bool read = false`.
- `bool visibleTo(const Student& student, int day) const` — Скрывает уведомление до срока или от другого аккаунта.
- `void acknowledge(const Student& student, int day)` — Отмечает доступное уведомление прочитанным.

**`Inbox`.** Личный кабинет с уведомлениями о курсах.

- Поля — `std::vector<Notification> messages_`.
- `void deliver(const Announcement& item, const Course& course, const Instructor& instructor, const Enrollment& enrollment, const Student& student, int day)` — Добавляет уведомление участнику после публикации объявления.
- `int unread(const Student& student, int day) const` — Считает непрочитанные уведомления.
- `void read(std::string_view id, const Student& student, int day)` — Отмечает сообщение владельца прочитанным.

**`LiveClass`.** Онлайн-занятие со временем и вместимостью.

- Поля — `std::string id`, `std::string courseId`, `StudyWindow slot`, `int capacity = 0`, `std::set<std::string> attendees`.
- `void reserve(const Course& course, const Enrollment& enrollment, const Student& student, int day)` — Проверяет запись и бронирует место.
- `bool mayJoin(const Student& student, int day, int minute) const` — Открывает занятие в его время зарегистрированному учащемуся.

**`Attendance`.** Интервал участия учащегося в онлайн-занятии.

- Поля — `std::string studentId`, `std::string classId`, `int entered = 0`, `int left = 0`.
- `int attended(const LiveClass& meeting, const Student& student) const` — Считает минуты участия в пределах занятия.
- `bool qualifies(const LiveClass& meeting, const Student& student, int minimumPercent) const` — Проверяет порог посещаемости.

**`MentorAppointment`.** Консультация учащегося с преподавателем.

- Поля — `std::string studentId`, `std::string mentorId`, `std::string topic`, `StudyWindow slot`, `bool confirmed = false`.
- `void confirm(const Student& student, const Instructor& instructor, StudyCalendar& calendar)` — Подтверждает подходящего наставника и время в календаре.
- `bool clashesWith(const LiveClass& meeting, const Student& student) const` — Обнаруживает конфликт с зарегистрированным занятием.

**`LearningPlatform`.** Общий интерфейс для основного сценария платформы.

- Поля — `CourseCatalog catalog_`, `EnrollmentDesk enrollment_`, `ProgressTracker progress_`, `Gradebook grades_`, `CertificateRegister certificates_`, `std::vector<QuizResult> attempts_`.
- `void publish(const Course& course)` — Публикует курс в каталоге. Служебный метод.
- `Enrollment enroll(const Student& student, const Cohort& cohort, int day, Waitlist& queue)` — Записывает на поток опубликованного курса. Служебный метод.
- `void withdraw(const Student& student, const Cohort& cohort)` — Отменяет запись и освобождает место. Служебный метод.
- `void finish(const Student& student, const StudySession& session)` — Фиксирует завершение урока через действующую запись.
- `QuizResult submit(const Student& student, const Quiz& quiz, const AnswerSheet& sheet)` — Фиксирует попытку теста вместе с обновлением журнала.
- `Submission submit(const Student& student, const Assignment& assignment, std::string text, int day)` — Проверяет право учащегося сдавать задание.
- `Grade grade(const Assignment& assignment, Submission& submission, const Instructor& instructor, const std::map<std::string,int>& scores, int day)` — Согласованно записывает оценку и закрывает проверку работы.
- `Certificate certify(const Student& student, std::string_view courseId, const CompletionRule& rule, int day)` — Выдаёт сертификат по действующей записи.
- `const CourseCatalog& catalog() const` — Даёт доступ к чтению каталога. Служебный метод.
- `const ProgressTracker& progress() const` — Даёт доступ к чтению прогресса. Служебный метод.
- `const Gradebook& grades() const` — Даёт доступ к чтению журнала. Служебный метод.

## Исключения

`PlatformError` объединяет все исключения модели. Специализированные классы определены в `common.h`.

| Исключение | Когда возникает |
| --- | --- |
| `ValidationError` | Данные объекта или настройки выходят за допустимые значения. |
| `DuplicateError` | Повтор идентификатора, записи, результата или уведомления. |
| `NotFoundError` | Курс, урок, запись, документ или сообщение отсутствуют. |
| `AccessError` | Пользователь или преподаватель не имеет права выполнить действие. |
| `ScheduleError` | Некорректное время, превышение лимита или пересечение сессий. |
| `EnrollmentError` | Нарушены сроки, принадлежность потока или порядок очереди. |
| `CapacityError` | Свободных мест в потоке или на занятии нет. |
| `DeadlineError` | Попытка сдать работу вне разрешённого срока. |
| `AttemptError` | Повторная попытка или ответы нарушают правила теста. |
| `GradingError` | Недопустимая оценка, критерий или состояние работы. |
| `ProgressError` | Нарушена последовательность уроков или условия завершения. |
| `CertificateError` | Сертификат нельзя выдать, отозвать или использовать как подтверждение. |
| `DiscussionError` | Ветка закрыта или данные сообщения недопустимы. |

