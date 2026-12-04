CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -pedantic -O2 -Iinclude
LDFLAGS = -lpthread -ldl -lm

TARGET = bredalboard
SRC_DIR = src
OBJ_DIR = build

BRED = ./examples/tube_screamer.bred

SRCS = $(wildcard $(SRC_DIR)/*.cpp)
OBJS = $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))
DEPS = $(OBJS:.o=.d)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(DEPS)

run: $(TARGET)
	./$(TARGET) $(BRED)

clean:
	rm -rf $(OBJ_DIR) $(TARGET) soundfiles/output.wav