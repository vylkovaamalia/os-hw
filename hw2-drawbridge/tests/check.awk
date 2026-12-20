# Проверяем допустимый порядок событий по журналу.
function check(ok) {
    if (!ok) {
        print "Нарушение в строке", NR, $0
        exit 1
    }
}
$3 == "ROAD_OPEN"           { check(!state || state == 10); state = 1 }
$3 == "CAR_ENTER"           { check(state == 1 && !busy); busy = $5 }
$3 == "CAR_EXIT"            { check(state <= 3.5 && busy == $5); busy = ""; done++ }
$3 == "ROAD_STOP"           { check(state == 1); state = 2 }
$3 == "BARRIER_CLOSE_START" { check(state == 2); state = 3 }
$3 == "BARRIER_CLOSE_DONE"  { check(state == 3); if (busy) waited++; state = 3.5 }
$3 == "ROAD_CLEAR"          { check(state == 3.5 && !busy); state = 4 }
$3 == "RAISE_START"         { check(state == 4 && !busy); state = 5 }
$3 == "RAISE_DONE"          { check(state == 5); state = 6 }
$3 == "WATER_OPEN"          { check(state == 6); state = 7 }
$3 == "SHIP_ENTER"          { check(state == 7 && !busy); busy = $5 }
$3 == "SHIP_EXIT"           { check(state == 7 && busy == $5); busy = ""; done++ }
$3 == "WATER_STOP"          { check(state == 7 && !busy); state = 8 }
$3 == "LOWER_START"         { check(state == 8); state = 8.5 }
$3 == "LOWER_DONE"          { check(state == 8.5); state = 9 }
$3 == "LOCKED"              { check(state == 9); state = 9.5 }
$3 == "BARRIER_OPEN_START"  { check(state == 9.5); state = 9.75 }
$3 == "BARRIER_OPEN_DONE"   { check(state == 9.75); state = 10 }
$3 == "SERVED"              { check($4 == "total=" (done+0)); summary = 1 }
END { if (!summary || (mixed && !waited)) exit 1 }
