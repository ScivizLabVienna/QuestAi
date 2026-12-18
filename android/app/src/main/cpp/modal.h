#pragma once
struct android_app;
void modal_start(android_app* app);
void modal_focus(bool active);
void modal_output(float hz,float volume);
// Ten continuous accents, left then right, thumb through little. Null releases all.
void modal_fingers(const float* accents);
void modal_read(float& mic,float& light,float& movement,bool& hasMic,bool& hasCamera);
void modal_stop();
