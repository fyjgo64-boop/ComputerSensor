int32 NO_SELECTION=-1

std_msgs/Header header
# Preferred push target among the configured target IDs; NO_SELECTION if absent.
int32 selected_id
# True when selection used calibrated metric pose distance. When false, equal-size
# tags are ranked by apparent image area as a temporary uncalibrated fallback.
bool selection_uses_pose
# detections[0] is the preferred target; remaining detections follow nearest-first.
AprilTagDetection[] detections
