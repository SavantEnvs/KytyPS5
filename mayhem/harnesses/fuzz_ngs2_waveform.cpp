// libSceNgs2 waveform parsing (src/libs/ngs2.cpp): the guest passes a sound file's bytes to
// sceNgs2ParseWaveformData, which reads RIFF/WAVE, VAG and ATRAC9 container headers into the
// waveform info the sampler voices then play from. The .cpp is included as upstream's
// tests/Ngs2SamplerTests.cpp does; the input is the whole file.
#include "libs/ngs2.cpp"

using namespace Libs::Audio::Ngs2;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	Ngs2WaveformInfo info {};
	(void)Ngs2ParseWaveformData(size == 0 ? nullptr : data, size, &info);
	return 0;
}
