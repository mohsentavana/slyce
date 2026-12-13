#include "store.h"
#include <stdarg.h>
Store gStore;
void Store::logf(const char* fmt, ...) {
    char b[100];
    va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof(b), fmt, ap); va_end(ap);
    _log[_head].at = millis();
    snprintf(_log[_head].text, sizeof(_log[_head].text), "%s", b);
    _head = (_head + 1) % 16;
    if (_n < 16) _n++;
    Serial.printf("[log] %s\n", b);
}
const char* Store::last() const {
    if (!_n) return "";
    return _log[(_head + 15) % 16].text;
}
