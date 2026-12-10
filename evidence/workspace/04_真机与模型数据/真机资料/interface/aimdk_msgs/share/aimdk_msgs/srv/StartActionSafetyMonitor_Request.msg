# Start a Coreon-owned action safety monitoring session.
CommonRequest header

uint64 request_id
uint64 action_instance_id

uint8 action_type
string action_id

uint8 source_form
uint8 target_form
float32 range
float32 height
uint8 direction
builtin_interfaces/Time action_start_stamp

