#pragma once
bool beginRecorderAudio(bool speaker, int levelDb);
void setRecorderAudio(int note, int breath, int heldNote=-1, int droneLevel=0, int master=0);

void serviceRecorderAudio();
