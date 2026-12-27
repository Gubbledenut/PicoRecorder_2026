#pragma once
bool beginRecorderAudio(bool speaker, int levelDb);
void setRecorderAudio(int note, int breath, int heldNote=-1, int droneLevel=0, int master=0);

void serviceRecorderAudio();

// The local browser uses the same 44.1 kHz loops as the DAC.
const int16_t *recorderSample(unsigned index, uint32_t &count, int &midi, float &root);

void setRecorderEffects(int bend,int span,int mod);
