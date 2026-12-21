CREATE TABLE schedule_plan (
    student_id VARCHAR(5) NOT NULL,
    sec_id VARCHAR(8) NOT NULL,
    course_id VARCHAR(8) NOT NULL,
    semester VARCHAR(6) NOT NULL,
    year NUMERIC(4,0) NOT NULL,
    PRIMARY KEY (student_id, sec_id, semester , year),
    FOREIGN KEY (student_id) REFERENCES student(ID) ON DELETE CASCADE,

    FOREIGN KEY (course_id, sec_id , semester, year) ON DELETE CASCADE,
    section(course_id, sec_id , sesmester , year ),
    FOREIGN KEY (section) ON DELETE CASCADE,
    CHECK (semester IN (('FALL'),('WINTER'),('SUMMER'),('SPRING')),
    CHECK (year > 1701 AND year < 2100)
) ENGINE=InnoDB;

