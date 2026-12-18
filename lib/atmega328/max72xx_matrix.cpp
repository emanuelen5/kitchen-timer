#include "max72xx_matrix.h"
#include "util.h"
#include "max72xx.h"
#include "SPI.h"

static uint8_t matrix_buffer[MAX72XX_NUM_DEVICES][ROW_COUNT];

static inline uint8_t pixel_to_device_index(uint8_t x, uint8_t y)
{
    return 3 - ((y / 8) * 2 + (x / 8));
}

static inline uint8_t pixel_to_device_row(uint8_t y)
{
    return 7 - (y % 8);
}

static inline uint8_t pixel_to_bit(uint8_t x)
{
    return x % 8;
}

void matrix_set_pixel(uint8_t x, uint8_t y, bool is_on)
{
    if (x >= MATRIX_COL_WIDTH || y >= MATRIX_ROW_HEIGHT)
        return;

    const uint8_t device_index = pixel_to_device_index(x, y);
    const uint8_t row_index = pixel_to_device_row(y);
    const uint8_t bit_offset = pixel_to_bit(x);

    uint8_t row_value = matrix_buffer[device_index][row_index];
    if (is_on)
        row_value |= bit(bit_offset);
    else
        row_value &= ~bit(bit_offset);

    matrix_buffer[device_index][row_index] = row_value;
}

// Updates a row in each half of the display. From row 0 and up, they go from
// the middle of the display and outwards, so that the rows on both sides of the
// middle change together. Otherwise something that moves looks broken in two
// there until the last row is sent.
static inline void matrix_update_all_for_row(uint8_t row)
{
    max72xx_cmd_t cmds[MAX72XX_NUM_DEVICES];

    for (uint8_t device = 0; device < MAX72XX_NUM_DEVICES; device++)
    {
        const uint8_t spi_buffer_index = MAX72XX_NUM_DEVICES - 1 - device; // We send the last one first since they are shifted in
        const bool is_in_lower_half = device < MAX72XX_NUM_DEVICES / 2;
        const uint8_t device_row = is_in_lower_half ? ROW_COUNT - 1 - row : row;
        cmds[spi_buffer_index].reg = (max72xx_reg_t)(Max72XX_Digit0 + device_row);
        cmds[spi_buffer_index].data = matrix_buffer[device][device_row];
    }

    max72xx_send_commands(cmds, MAX72XX_NUM_DEVICES);
}

void matrix_update(void)
{
    for (uint8_t row = 0; row < ROW_COUNT; row++)
    {
        matrix_update_all_for_row(row);
    }
}

bool matrix_update_next_row(void)
{
    static uint8_t next_row = 0;

    if (is_SPI_transfer_ongoing())
        return false;

    matrix_update_all_for_row(next_row);
    next_row++;
    if (next_row == ROW_COUNT)
    {
        next_row = 0;
        return true;
    }
    return false;
}

void matrix_buffer_clear(void)
{
    for (uint8_t row = 0; row < ROW_COUNT; row++)
    {
        for (uint8_t device = 0; device < MAX72XX_NUM_DEVICES; device++)
        {
            matrix_buffer[device][row] = 0x00;
        }
    }
}

