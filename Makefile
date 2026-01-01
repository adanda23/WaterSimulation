CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra -Iimgui
LDFLAGS = -lGL -lGLEW -lglfw -lm

TARGET = water_sim
SOURCES = main.cpp \
          imgui/imgui.cpp \
          imgui/imgui_draw.cpp \
          imgui/imgui_tables.cpp \
          imgui/imgui_widgets.cpp \
          imgui/imgui_impl_glfw.cpp \
          imgui/imgui_impl_opengl3.cpp
OBJECTS = $(SOURCES:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) imgui/*.o

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean run