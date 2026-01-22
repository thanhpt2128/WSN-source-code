#include "my_sensor.h"

int16_t read_temp(void)
{
	return 378;
}
uint16_t read_hum_air(void)
{
	return 801;
}
uint16_t read_hum_soil(void)
{
	return 309;
}
uint16_t read_battery(void)
{
	return 87;
}

void read_sensors(data_parameters* data)
{
	data->temp = read_temp();
	data->hum_air = read_hum_air();
	data->hum_soil = read_hum_soil();
	data->battery = read_battery();
}

uint8_t check_thresholds(data_parameters* data)
{
	if(data->temp > TEMP_THRESHOLD_HIGH * 10 			|| data->temp < TEMP_THRESHOLD_LOW * 10
			|| data->hum_air > HUMIDITY_AIR_HIGH * 10 		|| data->hum_air < HUMIDITY_AIR_LOW * 10
			|| data->hum_soil > HUMIDITY_SOIL_HIGH * 10 	|| data->hum_soil < HUMIDITY_SOIL_LOW * 10) return 1;
	else return 0;
}
