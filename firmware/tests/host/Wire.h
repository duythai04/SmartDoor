#pragma once
struct MockWire {void begin(){} void setClock(int){}};
extern MockWire Wire;
