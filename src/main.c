#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "app/app.h"

void app_main(void)
{
    app_init();
    while (1) {
        app_run();
    }
}