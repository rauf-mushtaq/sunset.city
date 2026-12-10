// The car radio's music (SunsetCityRadio.cpp), run here without Unreal: the stand-in headers in stub/ are just enough for it to compile.
// Plays each station for a minute and a half and checks that it is never silent for long, never past full scale and never NaN, that it
// fades to nothing when turned down and is silent when off. Run by tests/unrealcode.mjs.
#include "SunsetCityRadio.h"
#include <cstdio>
#include <vector>
struct Test : USunsetCityRadio { Test() : USunsetCityRadio(FObjectInitializer()) {} bool I(int32 r) { return Init(r); } int32 G(float* o, int32 n) { return OnGenerateAudio(o, n); } };
int main() {
  Test R; int32 Rate = 48000; R.I(Rate); int fails = 0;
  std::vector<float> buf(512);
  for (int st = 0; st < 3; ++st) {
    R.Tune(st); R.SetLoudness(1.f);
    double sum2 = 0; float peak = 0; long n = 0, quiet = 0; bool bad = false; double block2 = 0; int blk = 0;
    for (int b = 0; b < Rate * 90 / 512; ++b) {
      R.G(buf.data(), 512);
      for (float x : buf) { if (!std::isfinite(x)) bad = true; if (b * 512 > Rate * 2) { sum2 += x * x; peak = std::max(peak, std::fabs(x)); ++n; block2 += x*x; if (++blk == 4800) { if (block2 / 4800 < 1e-6) ++quiet; block2 = 0; blk = 0; } } }
    }
    double rms = std::sqrt(sum2 / n);
    printf("%ls: rms %.3f peak %.3f silent tenths %ld/%ld %s\n", USunsetCityRadio::StationName(st).S.c_str(), rms, peak, quiet, n / 4800, bad ? "NaN!" : "");
    if (bad || rms < 0.02 || rms > 0.6 || peak > 1.0f || quiet > n / 4800 / 10) ++fails;
  }
  // turned down: fades to silence and stays silent
  R.SetLoudness(0.f); float last = 1;
  for (int b = 0; b < Rate * 3 / 512; ++b) { R.G(buf.data(), 512); last = 0; for (float x : buf) last = std::max(last, std::fabs(x)); }
  printf("after turning down: %.6f\n", last); if (last > 1e-3) ++fails;
  R.Tune(-1); R.SetLoudness(1.f); R.G(buf.data(), 512); float off = 0; for (float x : buf) off = std::max(off, std::fabs(x));
  printf("off: %.6f\n", off); if (off > 0) ++fails;
  printf(fails ? "FAILED %d\n" : "all passed\n", fails); return fails;
}
