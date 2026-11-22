#include "bms_app.h"
#include <string.h>

void BMS_App_Init(BMS_AppState_t *app) {
    memset(app, 0, sizeof(BMS_AppState_t));
    app->fault_flags = BMS_FAULT_NONE;
}

void BMS_App_Process(BMS_AppState_t *app, LTC6811_PackData_t *pack, int read_status) {
    /* --- A-REQ-04 : Détection de Perte de Communication --- */
    if (read_status != LTC6811_OK) {
        app->comm_loss_counter++;
        if (app->comm_loss_counter >= DEBOUNCE_LIMIT) {
            app->fault_flags |= BMS_FAULT_COMM_LOSS;
        }
        return; /* Ne pas évaluer les tensions si la donnée SPI est corrompue */
    } else {
        app->comm_loss_counter = 0;
    }

    uint32_t min_voltage = 0xFFFFFFFF;

    /* --- A-REQ-01 et A-REQ-03 : Surtension, Sous-tension et Fil ouvert --- */
    for (int i = 0; i < TOTAL_CELLS; i++) {
        uint32_t v = pack->cell_voltage_mv[i];

        if (v < min_voltage) {
            min_voltage = v;
        }

        /* Test Fil Ouvert (Open-Wire) */
        if (v >= OPEN_WIRE_SAT_MV) {
            if (++app->open_wire_debounce[i] >= DEBOUNCE_LIMIT) {
                app->fault_flags |= BMS_FAULT_OPEN_WIRE;
            }
        } else {
            app->open_wire_debounce[i] = 0;
        }

        /* Test Surtension (OV) */
        if (v >= OV_THRESHOLD_MV && v < OPEN_WIRE_SAT_MV) {
            if (++app->ov_debounce[i] >= DEBOUNCE_LIMIT) {
                app->fault_flags |= BMS_FAULT_OV;
            }
        } else {
            app->ov_debounce[i] = 0;
        }

        /* Test Sous-tension (UV) */
        if (v <= UV_THRESHOLD_MV) {
            if (++app->uv_debounce[i] >= DEBOUNCE_LIMIT) {
                app->fault_flags |= BMS_FAULT_UV;
            }
        } else {
            app->uv_debounce[i] = 0;
        }
    }

    /* --- A-REQ-02 : Détection de Surchauffe (OT) --- */
    if (pack->gpio_mv[0] >= OT_THRESHOLD_MV) {
        if (++app->ot_debounce >= DEBOUNCE_LIMIT) {
            app->fault_flags |= BMS_FAULT_OT;
        }
    } else {
        app->ot_debounce = 0;
    }

    /* --- A-REQ-05 : Logique d'Équilibrage Passif --- */
    app->balancing_mask = 0;
    for (int i = 0; i < TOTAL_CELLS; i++) {
        uint32_t v = pack->cell_voltage_mv[i];
        if (v > BALANCING_MIN_MV && v > (min_voltage + BALANCING_DELTA_MV)) {
            app->balancing_mask |= (1 << i);
        }
    }
}
