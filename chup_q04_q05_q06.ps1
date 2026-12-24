# Script ho tro chay tung ca Q04, Q05, Q06 (T07, T08, T18, T19, T09, T10, T11, T12, T20)
# Moi ca tu dong RESET DB, chay SQL + chuong trinh C, roi dung lai de ban bam Windows + Shift + S chup man hinh.
# LUU Y: Xoa file script nay truoc khi nen nop bai!

param(
    [string]$Mssv = "MSSV"
)

$ErrorActionPreference = "Stop"
$db  = Join-Path $PSScriptRoot "db.cnf"
$exe = Join-Path $PSScriptRoot "build\tkb_cli.exe"
$outDir = Join-Path $PSScriptRoot "evidence\members\$Mssv"

if (-not (Test-Path $db))  { throw "Khong tim thay db.cnf tai $db" }
if (-not (Test-Path $exe)) { throw "Khong tim thay $exe (hay bien dich truoc)" }

New-Item -ItemType Directory -Force $outDir | Out-Null

function Reset-TestDb {
    @"
USE university_btl_nhom04;
DELETE FROM schedule_plan WHERE student_id = '123';
DELETE FROM takes WHERE ID = '123' AND grade IS NULL;
INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note) VALUES
('123', '105', '1', 'Fall', 2009, 'PLANNED', 'Test slot C'),
('123', '304', '1', 'Fall', 2009, 'PLANNED', 'Test chong gio C<->H'),
('123', '242', '1', 'Fall', 2009, 'PLANNED', 'Test trung cung slot C'),
('123', '679', '1', 'Spring', 2010, 'PLANNED', 'Test lop sach (slot D)');
SELECT COUNT(*) AS takes_123 FROM takes WHERE ID = '123';
"@ | mysql --defaults-extra-file=$db
}

function Invoke-Q04Sql([string]$sid, [string]$cid, [string]$sec, [string]$sem, [int]$yr) {
    @"
SET @sid='$sid'; SET @cid='$cid'; SET @sec='$sec'; SET @sem='$sem'; SET @yr=$yr;
WITH target_slot AS (
    SELECT course_id, sec_id, time_slot_id FROM section
    WHERE course_id=@cid AND sec_id=@sec AND semester=@sem AND year=@yr
),
existing AS (
    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title
    FROM takes tk
    JOIN section s ON s.course_id=tk.course_id AND s.sec_id=tk.sec_id AND s.semester=tk.semester AND s.year=tk.year
    JOIN course c ON c.course_id=tk.course_id
    WHERE tk.ID=@sid AND tk.semester=@sem AND tk.year=@yr
    UNION ALL
    SELECT sp.status AS src, sp.course_id, sp.sec_id, s.time_slot_id, c.title
    FROM schedule_plan sp
    JOIN section s ON s.course_id=sp.course_id AND s.sec_id=sp.sec_id AND s.semester=sp.semester AND s.year=sp.year
    JOIN course c ON c.course_id=sp.course_id
    WHERE sp.student_id=@sid AND sp.semester=@sem AND sp.year=@yr AND sp.status IN ('PLANNED','CONFLICT')
)
SELECT e.src, e.course_id, e.sec_id, e.title, e.time_slot_id AS existing_slot, t.time_slot_id AS new_slot,
       CASE WHEN e.time_slot_id=t.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
FROM existing e CROSS JOIN target_slot t
WHERE NOT (e.course_id=t.course_id AND e.sec_id=t.sec_id)
  AND fn_slots_overlap(e.time_slot_id, t.time_slot_id)=1;
"@ | mysql --defaults-extra-file=$db
}

function Invoke-Q05Sql([string]$sid, [string]$sem, [int]$yr) {
    @"
SET @sid='$sid'; SET @sem='$sem'; SET @yr=$yr;
WITH stu_secs AS (
    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title
    FROM takes tk
    JOIN section s ON s.course_id=tk.course_id AND s.sec_id=tk.sec_id AND s.semester=tk.semester AND s.year=tk.year
    JOIN course c ON c.course_id=tk.course_id
    WHERE tk.ID=@sid AND tk.semester=@sem AND tk.year=@yr
    UNION ALL
    SELECT sp.status AS src, sp.course_id, sp.sec_id, s.time_slot_id, c.title
    FROM schedule_plan sp
    JOIN section s ON s.course_id=sp.course_id AND s.sec_id=sp.sec_id AND s.semester=sp.semester AND s.year=sp.year
    JOIN course c ON c.course_id=sp.course_id
    WHERE sp.student_id=@sid AND sp.semester=@sem AND sp.year=@yr AND sp.status IN ('PLANNED','CONFLICT')
)
SELECT a.src AS src_1, a.course_id AS course_1, a.sec_id AS sec_1, a.time_slot_id AS slot_1,
       b.src AS src_2, b.course_id AS course_2, b.sec_id AS sec_2, b.time_slot_id AS slot_2,
       CASE WHEN a.time_slot_id=b.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
FROM stu_secs a JOIN stu_secs b ON (a.course_id<b.course_id OR (a.course_id=b.course_id AND a.sec_id<b.sec_id))
WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id)=1
ORDER BY a.course_id, a.sec_id, b.course_id, b.sec_id;
"@ | mysql --defaults-extra-file=$db
}

function Pause-ForScreenshot([string]$fileName) {
    Write-Host ""
    Write-Host ">>> Bam Windows + Shift + S de chup man hinh!" -ForegroundColor Yellow
    Write-Host ">>> Luu thanh: $outDir\$fileName" -ForegroundColor Cyan
    [void](Read-Host "Chup xong bam Enter de sang ca tiep theo")
}

# === Q04 ===
Clear-Host
Write-Host "=== [1/9] Q04 - T07: Lop khong trung (SV 123, 679-1 Spring 2010) ===" -ForegroundColor Green
Reset-TestDb
Write-Host "-- SQL (mong doi: 0 dong) --"
Invoke-Q04Sql '123' '679' '1' 'Spring' 2010
Write-Host "-- Chuong trinh C (4 -> 123 -> 679 -> 1 -> Spring -> 2010) --"
"4`n123`n679`n1`nSpring`n2010`n0`n" | & $exe $db
Pause-ForScreenshot "Q04_T07.png"

Clear-Host
Write-Host "=== [2/9] Q04 - T08: Lop chong gio C<->H (SV 123, 304-1 Fall 2009) ===" -ForegroundColor Green
Reset-TestDb
Write-Host "-- SQL (mong doi: 2 dong TIME_OVERLAP) --"
Invoke-Q04Sql '123' '304' '1' 'Fall' 2009
Write-Host "-- Chuong trinh C (4 -> 123 -> 304 -> 1 -> Fall -> 2009) --"
"4`n123`n304`n1`nFall`n2009`n0`n" | & $exe $db
Pause-ForScreenshot "Q04_T08.png"

Clear-Host
Write-Host "=== [3/9] Q04 - T18: Cung gio khac ngay (SV 123, co 408-1, them 631-1 Spring 2007) ===" -ForegroundColor Green
Reset-TestDb
"INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year) VALUES ('123', '408', '1', 'Spring', 2007);" | mysql --defaults-extra-file=$db
Write-Host "-- SQL (mong doi: 0 dong) --"
Invoke-Q04Sql '123' '631' '1' 'Spring' 2007
Write-Host "-- Chuong trinh C (4 -> 123 -> 631 -> 1 -> Spring -> 2007) --"
"4`n123`n631`n1`nSpring`n2007`n0`n" | & $exe $db
Pause-ForScreenshot "Q04_T18.png"

Clear-Host
Write-Host "=== [4/9] Q04 - T19: Lop chua co gio hoc (SV 123, co 476-1, them 843-1 Fall 2010) ===" -ForegroundColor Green
Reset-TestDb
"INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year) VALUES ('123', '476', '1', 'Fall', 2010);" | mysql --defaults-extra-file=$db
Write-Host "-- Kiem tra slot cua 843-1 --"
"SELECT course_id, sec_id, semester, year, time_slot_id FROM section WHERE course_id='843' AND sec_id='1' AND semester='Fall' AND year=2010;" | mysql --defaults-extra-file=$db
Write-Host "-- Chuong trinh C (4 -> 123 -> 843 -> 1 -> Fall -> 2010) --"
"4`n123`n843`n1`nFall`n2010`n0`n" | & $exe $db
Pause-ForScreenshot "Q04_T19.png"

# === Q05 ===
Clear-Host
Write-Host "=== [5/9] Q05 - T09: Co trung (SV 46260, Fall 2009) ===" -ForegroundColor Green
Reset-TestDb
Write-Host "-- SQL (mong doi: 3 cap) --"
Invoke-Q05Sql '46260' 'Fall' 2009
Write-Host "-- Chuong trinh C (5 -> 46260 -> Fall -> 2009) --"
"5`n46260`nFall`n2009`n0`n" | & $exe $db
Pause-ForScreenshot "Q05_T09.png"

Clear-Host
Write-Host "=== [6/9] Q05 - T10: Khong trung (SV 123, Spring 2010) ===" -ForegroundColor Green
Reset-TestDb
Write-Host "-- SQL (mong doi: 0 dong) --"
Invoke-Q05Sql '123' 'Spring' 2010
Write-Host "-- Chuong trinh C (5 -> 123 -> Spring -> 2010) --"
"5`n123`nSpring`n2010`n0`n" | & $exe $db
Pause-ForScreenshot "Q05_T10.png"

# === Q06 ===
Clear-Host
Write-Host "=== [7/9] Q06 - T11: Them / Sua / Xoa 476-1 Fall 2010 ===" -ForegroundColor Green
Reset-TestDb
"6`n123`n476`n1`nFall`n2010`nthu`n7`n123`n476`n1`nFall`n2010`nCANCELLED`nTam huy`n8`n123`n476`n1`nFall`n2010`n8`n123`n476`n1`nFall`n2010`n0`n" | & $exe $db
Write-Host "-- Bang schedule_plan sau T11 (mong doi: 4 dong mau) --"
"SELECT course_id, sec_id, semester, year, status, note FROM schedule_plan WHERE student_id='123';" | mysql --defaults-extra-file=$db
Pause-ForScreenshot "Q06_T11_sau.png"

Clear-Host
Write-Host "=== [8/9] Q06 - T12: Cac truong hop bi tu choi (1062, 1452, 242-9) ===" -ForegroundColor Green
Reset-TestDb
"6`n123`n679`n1`nSpring`n2010`n`n6`n99999`n679`n1`nSpring`n2010`n`n6`n123`n242`n9`nFall`n2009`n`n0`n" | & $exe $db
Write-Host "-- Bang schedule_plan sau T12 (mong doi: van 4 dong mau) --"
"SELECT course_id, sec_id, semester, year, status, note FROM schedule_plan WHERE student_id='123';" | mysql --defaults-extra-file=$db
Pause-ForScreenshot "Q06_T12_sau.png"

Clear-Host
Write-Host "=== [9/9] Q06 - T20: Them lop trung lich 304-1 (lan 1: n, lan 2: y) ===" -ForegroundColor Green
Reset-TestDb
"DELETE FROM schedule_plan WHERE student_id='123' AND course_id='304' AND sec_id='1' AND semester='Fall' AND year=2009;" | mysql --defaults-extra-file=$db
Write-Host "-- Lan 1: chon n (huy) --"
"6`n123`n304`n1`nFall`n2009`n`nn`n0`n" | & $exe $db
"SELECT COUNT(*) AS so_dong_sau_n FROM schedule_plan WHERE student_id='123';" | mysql --defaults-extra-file=$db
Write-Host "-- Lan 2: chon y (luu CONFLICT) --"
"6`n123`n304`n1`nFall`n2009`n`ny`n0`n" | & $exe $db
"SELECT course_id, sec_id, semester, year, status, note FROM schedule_plan WHERE student_id='123';" | mysql --defaults-extra-file=$db
Pause-ForScreenshot "Q06_T20_sau.png"

# Khoi phuc DB ve dung 4 dong mau sau khi chup xong
Reset-TestDb | Out-Null
Write-Host ""
Write-Host "HOAN TAT! Da khoi phuc bang schedule_plan ve dung 4 dong mau." -ForegroundColor Green
Write-Host "Nho xoa file chup_q04_q05_q06.ps1 truoc khi nen nop bai." -ForegroundColor Yellow
