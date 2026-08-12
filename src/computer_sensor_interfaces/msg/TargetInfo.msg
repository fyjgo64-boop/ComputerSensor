uint8 TARGET_NONE=0
uint8 TARGET_OPPONENT=1
uint8 TARGET_SCORE=2
uint8 TARGET_AVOID=3
uint8 TARGET_OBSTACLE=4

uint8 FLAG_TARGET_VALID=1
uint8 FLAG_BEARING_VALID=2
uint8 FLAG_DISTANCE_VALID=4
uint8 FLAG_TARGET_STABLE=8

std_msgs/Header header
uint8 target
int16 bearing_deg
uint16 distance_mm
uint8 confidence
uint8 flags
bool simulated
