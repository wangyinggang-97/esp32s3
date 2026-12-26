# SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: CC0-1.0

import pytest
from pytest_embedded import Dut


@pytest.mark.esp32s3
@pytest.mark.octal_psram
def test_rgb_lcd_lvgl(dut: Dut) -> None:
    """Requires the board with the RGB panel and GT9xx attached."""
    dut.expect_exact('ES8388 verified: OUT1+OUT2, 16-bit PCM, 64 BCLK/frame, TRI=1', timeout=30)
    rates = dut.expect(rb'I2S edges/s MCLK=(\d+) BCLK=(\d+) LRCK=(\d+) DOUT=(\d+)', timeout=10)
    mclk, bclk, lrck, dout = map(int, rates.groups())
    assert 10500000 <= mclk <= 12000000
    assert 2600000 <= bclk <= 3050000
    assert 40000 <= lrck <= 48000
    assert dout > 0
    dut.expect_exact('UI ready 480x272, touch=1 audio=1', timeout=30)
