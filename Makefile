BUILD := build
CXXFLAGS := -std=c++17 -Wall -Wextra -O2

test: $(BUILD)/astro_check
	./$(BUILD)/astro_check

$(BUILD)/astro_check: test/host/astro_check.cpp src/astro/*.cpp src/astro/*.h
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) test/host/astro_check.cpp src/astro/*.cpp -o $@

clean:
	rm -rf $(BUILD)

.PHONY: test clean
