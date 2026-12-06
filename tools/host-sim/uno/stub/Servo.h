#pragma once
class Servo { public: bool a=false; void attach(int){a=true;} void write(int){} bool attached(){return a;} };
