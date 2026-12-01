CXX      ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -O2
TARGET   := flight_booking

all: $(TARGET)

$(TARGET): src/main.cpp
	$(CXX) $(CXXFLAGS) -o $(TARGET) src/main.cpp

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe

.PHONY: all run clean
