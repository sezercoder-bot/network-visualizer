CXXFLAGS ?= -O2 -Wall -Wextra
traffic-viewer: traffic.cpp
	$(CXX) $(CXXFLAGS) -std=c++17 -fPIC $< -o $@ $(shell pkg-config --cflags --libs Qt6Widgets)

.PHONY: test
test: traffic-viewer
	QT_QPA_PLATFORM=offscreen ./traffic-viewer --test
