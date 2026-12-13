#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include "config.h"

// Everything the operator needs comes off this little server: the capture to
// feed hashcat, the 22000 lines, and a status page you can watch from a phone.
class Web {
public:
    void begin();
    void loop();

private:
    WebServer _srv{80};
};

extern Web gWeb;
