BUILD := build
CXXFLAGS := -std=c++17 -Wall -Wextra -O2
PURE_SRC := src/astro/PrayerTimes.cpp src/astro/Lunar.cpp src/prayer/PrayerSchedule.cpp

test: $(BUILD)/astro_check $(BUILD)/schedule_check
	./$(BUILD)/astro_check
	./$(BUILD)/schedule_check

$(BUILD)/%: test/host/%.cpp $(PURE_SRC) $(wildcard src/astro/*.h src/prayer/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $< $(PURE_SRC) -o $@

clean:
	rm -rf $(BUILD)

.PHONY: test clean
