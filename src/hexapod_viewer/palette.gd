extends RefCounted
## The colours of the window: those of the mock-up, by what they are for.

const BACKGROUND := Color("14171a")
const LINE := Color("2c3238")
const GRID := Color("262b31")
const EMPTY_PICTURE := Color("2a2f35")
const TEXT := Color("dfe3e8")
const MUTED := Color("9aa3ad")
const BRIGHT := Color("e9edf1")
const BLUE := Color("338ced")
const ORANGE := Color("ff9a62")
const TEAL := Color("2fd6b0")
const GOOD := Color("4fd363")
const WARNING := Color("fbb315")
const ALARM := Color("ff7a6b")
const HORIZON := Color("ffd84a")
# Behind text that lies over the picture.
const SHADE := Color(0.078, 0.09, 0.102, 0.85)
# Laid over a picture that is not live.
const STALE := Color(1, 1, 1, 0.3)
