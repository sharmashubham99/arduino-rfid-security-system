CXX ?= g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wno-unused-parameter
FW = firmware/rfid_access_control

.PHONY: test wokwi clean

test:                      ## run logic unit tests and sketch smoke tests on this PC
	$(CXX) $(CXXFLAGS) -I $(FW) test/test_access_controller.cpp -o build_unit && ./build_unit
	$(CXX) $(CXXFLAGS) -DSIMULATE_READER=0 -I test/mocks -I $(FW) -include Arduino.h -x c++ test/sketch_smoke.cpp -o build_smoke_hw && ./build_smoke_hw | tail -1
	$(CXX) $(CXXFLAGS) -DSIMULATE_READER=1 -I test/mocks -I $(FW) -include Arduino.h -x c++ test/sketch_smoke.cpp -o build_smoke_sim && ./build_smoke_sim | tail -1

wokwi:                     ## refresh the Wokwi copy of the sketch (simulation mode)
	printf '#define SIMULATE_READER 1\n' > wokwi/sketch.ino
	cat $(FW)/rfid_access_control.ino >> wokwi/sketch.ino
	cp $(FW)/AccessController.h wokwi/

clean:
	rm -f build_*
