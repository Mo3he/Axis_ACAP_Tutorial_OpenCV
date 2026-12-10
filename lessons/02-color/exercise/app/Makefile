PROG = ocv_color
SRCS = main.cpp
PKGS = vdostream axevent axparameter glib-2.0

# OpenCV is C++, so the app is built with the C++ compiler ($CXX).
# --static asks pkg-config for everything a static OpenCV needs.
# No -Werror here, so it builds while TODOs are still open.
CXXFLAGS += -Wall -Wextra $(shell pkg-config --cflags opencv4 $(PKGS))
LDLIBS += $(shell pkg-config --static --libs opencv4) $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
