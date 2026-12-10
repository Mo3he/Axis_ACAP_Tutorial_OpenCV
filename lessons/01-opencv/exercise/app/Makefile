PROG = ocv_hello
SRCS = main.cpp
PKGS = vdostream glib-2.0

# OpenCV is C++, so the app is built with the C++ compiler ($CXX).
# --static asks pkg-config for everything a static OpenCV needs.
# No -Werror here, so it builds while TODOs are still open.
CXXFLAGS += -Wall -Wextra $(shell pkg-config --cflags opencv4 $(PKGS))
# TODO 1: Link OpenCV: add $(shell pkg-config --static --libs opencv4) before the other libraries.
#    --static asks for everything a static OpenCV needs.
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
