// Which sensor the firmware finds on a make-believe I2C bus (the headers here
// stand in for the Arduino core and the sensor libraries). Built once for
// SENSOR_AUTO and once for a single sensor; see .github/workflows/build.yaml.
#include "indoor_sensor.h"
#include <cstdlib>
SerialT Serial; int now,kind,ready,addr=0x76,powered,fail;
static String wake(const char*what,float t,const char*note,const char*name,int ms){float T,H;now=0;String n=readIndoorSensor(T,H);bool ok=(std::isnan(t)?std::isnan(T):T==t)&&n==note&&!std::string(name).compare(indoorSensorName())&&now==ms&&!powered;printf("%s %-34s T=%.0f note='%s' name=%s %dms\n",ok?"ok  ":"FAIL",what,T,n.c_str(),indoorSensorName(),now);if(!ok)exit(1);return n;}
int main(){
#ifdef SENSOR_AUTO
 wake("nothing wired, first wake",NAN,"","none",310);
 wake("nothing wired, later",NAN,"","none",10);
 kind=1; wake("BME280 added",21,"","BME280",10);
 addr=0x77; wake("BME280 at 0x77",21,"","BME280",10);
 kind=2; wake("BME680",22,"","BME680",10);
 kind=3; wake("SHT4x",23,"","SHT4x",10);
 fail=1; wake("SHT4x answers, no reading",NAN,"SHT4x read failed","SHT4x",160); fail=0;
 kind=0; wake("SHT4x comes loose",NAN,"SHT4x not found","SHT4x",310);
 kind=3; wake("back again",23,"","SHT4x",10);
 kind=1; ready=100; wake("slow BME280",21,"","BME280",310); ready=0;
 kind=4; wake("BMP280 (no humidity) instead",NAN,"BME280 not found","BME280",310);
#else
 kind=3; wake("BME280 build, SHT4x wired",NAN,"BME not found","none",10);
 kind=1; wake("BME280 build, BME280 wired",21,"","BME280",10);
#endif
}
