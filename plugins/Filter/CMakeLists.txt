# One source, three plugins
daw_fx(HighPass "High Pass" Hpf1 420 520 DEFINES FILTER_TYPE=0 SIDECHAIN SOURCES Ui.cpp Filter.h)
daw_fx(LowPass "Low Pass" Lpf1 420 520 DEFINES FILTER_TYPE=1 SIDECHAIN SOURCES Ui.cpp Filter.h)
daw_fx(BandPass "Band Pass" Bpf1 420 520 DEFINES FILTER_TYPE=2 SIDECHAIN SOURCES Ui.cpp Filter.h)
