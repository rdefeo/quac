#include "action_i.h"
#include "helpers/genie_encoder.h"
#include "helpers/genie_file.h"
#include "helpers/subghz_txrx.h"
#include "quac.h"

void action_genie_tx(void* context, const FuriString* action_path, FuriString* error) {
    App* app = context;
    if(!furi_string_empty(error))
        return;
    if(app->settings.genie_frequency != 315000000 && app->settings.genie_frequency != 390000000) {
        ACTION_SET_ERROR("Genie: Select 315 or 390 MHz in Settings");
        return;
    }

    File* file = storage_file_alloc(app->storage);
    SubGhzTxRx* txrx = NULL;
    const SubGhzDevice* device = NULL;
    bool started = false;
    bool charge_suppressed = false;
    GenieCode code;
    do {
        if(!storage_file_open(
               file, furi_string_get_cstr(action_path), FSAM_READ_WRITE, FSOM_OPEN_EXISTING)) {
            ACTION_SET_ERROR("Genie: Could not open file for read/write");
            break;
        }
        const char* failure = genie_file_read_code(file, &code);
        if(failure) {
            ACTION_SET_ERROR("%s", failure);
            break;
        }

        // Reuse Quac's radio selection and lifetime (including an external CC1101).
        // A local encoder avoids requiring a firmware-specific Genie protocol.
        txrx = subghz_txrx_alloc();
        device = subghz_devices_get_by_name(subghz_txrx_radio_device_get_name(txrx));
        if(!subghz_devices_is_frequency_valid(device, app->settings.genie_frequency)) {
            ACTION_SET_ERROR("Genie: Frequency not supported by radio");
            break;
        }
        subghz_devices_reset(device);
        subghz_devices_idle(device);
        subghz_devices_load_preset(device, FuriHalSubGhzPresetOok650Async, NULL);
        subghz_devices_set_frequency(device, app->settings.genie_frequency);
        // Use the device API's regional TX permission check, as for normal Sub-GHz.
        if(!subghz_devices_set_tx(device)) {
            ACTION_SET_ERROR("Genie: Transmission is not allowed at this frequency");
            break;
        }
        // Reserve before async TX so persistence failures cannot send a code.
        // Syncing first also reduces reuse after interruption; SD writes are not atomic.
        if(!genie_file_reserve(file, &code)) {
            ACTION_SET_ERROR("Genie: Could not save playback position; no code sent");
            break;
        }
        GenieEncoder encoder = { .key = code.key, .position = 0 };
        furi_hal_power_suppress_charge_enter();
        charge_suppressed = true;
        started = subghz_devices_start_async_tx(device, genie_encoder_yield, &encoder);
        if(!started) {
            ACTION_SET_ERROR("Genie: Could not start TX; one code reserved");
            break;
        }
        const uint32_t start = furi_get_tick();
        while(!subghz_devices_is_async_complete_tx(device)) {
            if(furi_get_tick() - start >= furi_ms_to_ticks(2000)) {
                ACTION_SET_ERROR("Genie: TX timed out; one code reserved");
                break;
            }
            furi_delay_ms(5);
        }
        // The async callback must stop before the stack encoder leaves scope.
        subghz_devices_stop_async_tx(device);
        started = false;
    } while(false);

    if(started)
        subghz_devices_stop_async_tx(device);
    if(device) {
        subghz_devices_idle(device);
        subghz_devices_sleep(device);
    }
    if(charge_suppressed)
        furi_hal_power_suppress_charge_exit();
    if(txrx)
        subghz_txrx_free(txrx);
    storage_file_close(file);
    storage_file_free(file);
}
