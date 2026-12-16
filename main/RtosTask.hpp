#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdint>

class RtosTask {
public:
    RtosTask(const char* name, uint32_t stackSize, UBaseType_t priority)
        : name_(name), stackSize_(stackSize), priority_(priority) {}

    virtual ~RtosTask() {
        if (handle_ != nullptr) {
            vTaskDelete(handle_);
        }
    }

    // Evitamos copias accidentales de una tarea del SO
    RtosTask(const RtosTask&) = delete;
    RtosTask& operator=(const RtosTask&) = delete;

    bool start() {
        BaseType_t res = xTaskCreate(
            &RtosTask::taskTrampoline,
            name_,
            stackSize_,
            this,
            priority_,
            &handle_
        );
        return res == pdPASS;
    }

protected:
    virtual void run() = 0;

private:
    static void taskTrampoline(void* pvParameters) {
        auto* instance = static_cast<RtosTask*>(pvParameters);
        if (instance) {
            instance->run();
        }
        vTaskDelete(nullptr);
    }

    const char* name_;
    uint32_t stackSize_;
    UBaseType_t priority_;
    TaskHandle_t handle_{nullptr};
};
