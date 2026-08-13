int32 id
geometry_msgs/Pose pose
float64 reprojection_error
geometry_msgs/Point32[4] corners
# Pixel coordinates: +x right, +y down.
geometry_msgs/Point32 center
geometry_msgs/Point32 image_center
# center - image_center, in pixels.
geometry_msgs/Point32 center_offset
