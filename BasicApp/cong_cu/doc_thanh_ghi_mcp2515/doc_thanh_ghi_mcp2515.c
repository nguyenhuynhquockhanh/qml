// SPDX-License-Identifier: GPL-2.0
/* Chan doan tuy chon, khong lien ket vao BasicApp. Chi SPI READ (0x03).
 * Dung spi_sync_transfer tren dung spi_device de SPI core serialize voi driver.
 * Khong unbind, reset, ghi thanh ghi, doi mode/clock, doc RX buffer hay phat CAN.
 */
#include <linux/module.h>
#include <linux/device.h>
#include <linux/spi/spi.h>
#include <linux/slab.h>
#include <linux/delay.h>

static int read_registers(struct spi_device *spi, u8 address, unsigned int count)
{
    u8 *tx = kzalloc(count + 2, GFP_KERNEL);
    u8 *rx = kzalloc(count + 2, GFP_KERNEL);
    struct spi_transfer transfer = {};
    int result;

    if (!tx || !rx) {
        kfree(tx);
        kfree(rx);
        return -ENOMEM;
    }
    tx[0] = 0x03;
    tx[1] = address;
    transfer.tx_buf = tx;
    transfer.rx_buf = rx;
    transfer.len = count + 2;
    result = spi_sync_transfer(spi, &transfer, 1);
    if (!result)
        pr_info("cluster_mcp_read address=%02x data=%*ph\n", address, count, rx + 2);
    else
        pr_err("cluster_mcp_read address=%02x error=%d\n", address, result);
    kfree(tx);
    kfree(rx);
    return result;
}

static int __init snapshot_init(void)
{
    struct device *device = bus_find_device_by_name(&spi_bus_type, NULL, "spi0.0");
    struct spi_device *spi;
    int sample, result = 0;

    if (!device)
        return -ENODEV;
    spi = to_spi_device(device);
    if (!device->driver || strcmp(device->driver->name, "mcp251x")
            || strcmp(spi->modalias, "mcp2515")) {
        put_device(device);
        return -ENODEV;
    }
    for (sample = 0; sample < 3 && !result; ++sample) {
        pr_info("cluster_mcp_read sample=%d spi_max_hz=%u\n", sample, spi->max_speed_hz);
        result = read_registers(spi, 0x0e, 2); /* CANSTAT, CANCTRL */
        if (!result) result = read_registers(spi, 0x1c, 2); /* TEC, REC */
        if (!result) result = read_registers(spi, 0x28, 6); /* CNF3..EFLG */
        if (!result) result = read_registers(spi, 0x30, 1); /* TXB0CTRL */
        if (!result) result = read_registers(spi, 0x40, 1); /* TXB1CTRL */
        if (!result) result = read_registers(spi, 0x50, 1); /* TXB2CTRL */
        if (!result) result = read_registers(spi, 0x60, 1); /* RXB0CTRL */
        if (!result) result = read_registers(spi, 0x70, 1); /* RXB1CTRL */
        if (!result && sample < 2) msleep(10);
    }
    put_device(device);
    return result;
}

static void __exit snapshot_exit(void) {}
module_init(snapshot_init);
module_exit(snapshot_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Optional MCP2515 read-only register snapshot; no CAN configuration changes");
