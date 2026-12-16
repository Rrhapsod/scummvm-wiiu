#include <coreinit/ios.h>
#include <mbedtls/entropy.h>
#include <mbedtls/platform_util.h>
#include <string.h>

/* IOS-CRYPTO generates the bytes. An unavailable device must fail TLS seeding. */
int mbedtls_hardware_poll(void *unused, unsigned char *out, size_t len, size_t *olen) {
    (void)unused;
    *olen = 0;
    if (!len)
        return 0;
    IOSHandle fd = IOS_Open("/dev/crypto", IOS_OPEN_READ);
    if (fd < 0)
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    unsigned char block[64] __attribute__((aligned(64)));
    int result = IOS_Ioctl(fd, 0x15, NULL, 0, block, sizeof(block));
    IOS_Close(fd);
    if (result == 0) {
        *olen = len < sizeof(block) ? len : sizeof(block);
        memcpy(out, block, *olen);
    }
    mbedtls_platform_zeroize(block, sizeof(block));
    return result == 0 ? 0 : MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
}

#include <coreinit/time.h>
#include <mbedtls/platform_time.h>
mbedtls_ms_time_t mbedtls_ms_time(void) {
    return (mbedtls_ms_time_t) OSTicksToMilliseconds(OSGetSystemTime());
}
