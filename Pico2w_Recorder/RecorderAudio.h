#pragma once
const char *recorderAudioStatus();
bool beginRecorderAudio(bool speaker, int levelDb);
void setRecorderAudio(int note,int breath,int master);

void serviceRecorderAudio();

// The local browser uses the same 44.1 kHz loops as the DAC.
const int16_t *recorderSample(unsigned index, uint32_t &count, int &midi, float &root);

void setRecorderEffects(int bend,int span,int mod);
