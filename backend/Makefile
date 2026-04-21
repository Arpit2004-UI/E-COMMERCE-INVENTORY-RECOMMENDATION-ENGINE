CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
TARGET   = server
SRC      = server.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)
	@echo "Build successful! Run with: ./server"

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET)
