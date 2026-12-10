# --------------------------------------------------------------------------------------------------------------
# Charge point navigation-sit task state published by task_engine for APP.
# topic: /aima/map/charge_point/navi_sit_state
# --------------------------------------------------------------------------------------------------------------

MessageHeader header

string task_id
string map_id

uint8 state
uint8 STATE_UNKNOWN  = 0
uint8 STATE_RUNNING  = 1
uint8 STATE_SUCCESS  = 2
uint8 STATE_FAILED   = 3
uint8 STATE_CANCELED = 4

string message
