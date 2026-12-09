#include "drivers/zb_lm1a_protocol.h"
#include "measurement/math_pythagoras.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint8_t measured[] = {0xAA,0,0,0x22,0,3,0,0,4,0xA3,0,0x1F,0xEB};

static void feed_measurement(ZbParser* p) {
    ZbFrame f;
    for(size_t i = 0; i < sizeof(measured); i++) {
        bool got = zb_parser_feed(p, measured[i], &f);
        assert(got == (i == sizeof(measured) - 1));
    }
    uint32_t mm = 0;
    uint16_t q = 0;
    assert(zb_frame_distance(&f, &mm, &q));
    assert(mm == 1187 && q == 31);
}

int main(void) {
    uint8_t out[9];
    const uint8_t single[] = {0xAA,0,0,0x20,0,1,0,0,0x21};
    const uint8_t cont[] = {0xAA,0,0,0x20,0,1,0,4,0x25};
    const uint8_t aim[] = {0xAA,0,1,0xBE,0,1,0,1,0xC1};
    const uint8_t off[] = {0xAA,0,1,0xBE,0,1,0,0,0xC0};
    const uint8_t hw_cmd[] = {0xAA,0x80,0,0x0A,0x8A};
    assert(zb_command_write(0x20,0,out) == 9 && memcmp(out,single,9) == 0);
    assert(zb_command_write(0x20,4,out) == 9 && memcmp(out,cont,9) == 0);
    const uint8_t single_slow[] = {0xAA,0,0,0x20,0,1,0,1,0x22};
    const uint8_t single_fast[] = {0xAA,0,0,0x20,0,1,0,2,0x23};
    const uint8_t cont_slow[] = {0xAA,0,0,0x20,0,1,0,5,0x26};
    const uint8_t cont_fast[] = {0xAA,0,0,0x20,0,1,0,6,0x27};
    assert(zb_command_write(0x20,ZbMeasureSingleSlow,out) == 9 && memcmp(out,single_slow,9) == 0);
    assert(zb_command_write(0x20,ZbMeasureSingleFast,out) == 9 && memcmp(out,single_fast,9) == 0);
    assert(zb_command_write(0x20,ZbMeasureContSlow,out) == 9 && memcmp(out,cont_slow,9) == 0);
    assert(zb_command_write(0x20,ZbMeasureContFast,out) == 9 && memcmp(out,cont_fast,9) == 0);
    assert(zb_command_write(0x1BE,1,out) == 9 && memcmp(out,aim,9) == 0);
    assert(zb_command_write(0x1BE,0,out) == 9 && memcmp(out,off,9) == 0);
    assert(zb_command_read(0xA,out) == 5 && memcmp(out,hw_cmd,5) == 0);
    const uint8_t sw_cmd[] = {0xAA,0x80,0,0x0C,0x8C};
    const uint8_t volt_cmd[] = {0xAA,0x80,0,0x06,0x86};
    const uint8_t stat_cmd[] = {0xAA,0x80,0,0x00,0x80};
    assert(zb_command_read(0x0C,out) == 5 && memcmp(out,sw_cmd,5) == 0);
    assert(zb_command_read(0x06,out) == 5 && memcmp(out,volt_cmd,5) == 0);
    assert(zb_command_read(0x00,out) == 5 && memcmp(out,stat_cmd,5) == 0);
    ZbParser p = {0};
    feed_measurement(&p);
    feed_measurement(&p); /* 连续帧，任意调用边界逐字节处理 */
    ZbFrame f;
    assert(!zb_parser_feed(&p, 0x55, &f));
    uint8_t bad[sizeof(measured)];
    memcpy(bad, measured, sizeof(bad));
    bad[12] ^= 1;
    for(size_t i=0; i<sizeof(bad); i++) assert(!zb_parser_feed(&p,bad[i],&f));
    assert(p.bad_checksum == 1);
    feed_measurement(&p);
    const uint8_t oversize[] = {0xAA,0,0,0x22,0xFF,0xFF};
    for(size_t i=0; i<sizeof(oversize); i++) assert(!zb_parser_feed(&p,oversize[i],&f));
    assert(p.bad_length == 1);
    feed_measurement(&p);
    const uint8_t hardware[] = {0xAA,0x80,0,0x0A,0,1,0x83,1,0x0F};
    for(size_t i=0; i<sizeof(hardware); i++) {
        bool got=zb_parser_feed(&p,hardware[i],&f);
        assert(got == (i == sizeof(hardware)-1));
    }
    assert(f.reg == 0xA && f.address == 0x80 && f.words == 1);
    uint32_t mm; uint16_t q;
    assert(!zb_frame_distance(&f,&mm,&q));
    /* 数据内含0xAA，不能被误当作新的帧头。 */
    uint8_t payload_aa[] = {0xAA,0,0,0x22,0,3,0,0,0xAA,1,0,0xAA,0};
    payload_aa[12] = zb_checksum(payload_aa+1,11);
    for(size_t i=0; i<sizeof(payload_aa); i++) {
        bool got=zb_parser_feed(&p,payload_aa[i],&f);
        assert(got == (i == sizeof(payload_aa)-1));
    }
    assert(zb_frame_distance(&f,&mm,&q) && mm == 43521 && q == 170);
    /* 手册 表4.2.26 0xEE 错误回复帧：0x000F 激光信号不稳定。 */
    const uint8_t err_frame[] = {0xEE,0,0,0,0,1,0,0x0F,0x10};
    for(size_t i=0; i<sizeof(err_frame); i++) {
        bool got = zb_parser_feed(&p, err_frame[i], &f);
        assert(got == (i == sizeof(err_frame) - 1));
    }
    uint16_t err_code = 0;
    assert(f.head == 0xEE);
    assert(!zb_frame_distance(&f, &mm, &q));
    assert(zb_frame_error(&f, &err_code) && err_code == 0x000F);
    assert(strcmp(zb_status_text(0x0007), "Too bright") == 0);
    assert(strcmp(zb_status_text(0x0008), "Weak signal") == 0);
    assert(strcmp(zb_status_text(0x0005), "Out of range") == 0);
    /* 状态查询正常回复 0x0000 不应触发 zb_frame_error。 */
    const uint8_t ok_status[] = {0xAA,0x80,0,0,0,1,0,0,0x81};
    for(size_t i=0; i<sizeof(ok_status); i++) {
        bool got = zb_parser_feed(&p, ok_status[i], &f);
        assert(got == (i == sizeof(ok_status) - 1));
    }
    assert(zb_frame_status(&f, &err_code) && err_code == 0x0000);
    assert(!zb_frame_error(&f, &err_code));
    /* 手册 表4.2.10 BCD 电源电压 0x3254 = 3254 mV。 */
    const uint8_t volt_reply[] = {0xAA,0x80,0,6,0,1,0x32,0x54,0x0D};
    for(size_t i=0; i<sizeof(volt_reply); i++) {
        bool got = zb_parser_feed(&p, volt_reply[i], &f);
        assert(got == (i == sizeof(volt_reply) - 1));
    }
    uint16_t mv = 0;
    assert(zb_frame_voltage_mv(&f, &mv) && mv == 3254);
    assert(!zb_decode_bcd_mv(0x3A54, &mv));
    MathPythagorasProjection pr;
    assert(math_pythagoras_project(10000,30,&pr));
    assert(fabsf(pr.vertical_mm-5000)<0.01f && fabsf(pr.horizontal_mm-8660.254f)<0.01f);
    assert(math_pythagoras_project(1000,-90,&pr) && pr.horizontal_mm == 0 && pr.vertical_mm == -1000);
    float diff;
    assert(math_pythagoras_height_difference(1000,-30,1000,30,&diff) && fabsf(diff-1000)<0.01f);
    assert(math_pythagoras_apply_baseline(1000,120,&diff) && diff == 1120);
    assert(!math_pythagoras_apply_baseline(100,-101,&diff));
    assert(!math_pythagoras_project(NAN,0,&pr));
    assert(!math_pythagoras_project(100,-91,&pr));
    puts("PASS: PDF command vectors, fragmented/adjacent frames, noise, checksum/length recovery, payload AA, distance/quality, geometry");
    return 0;
}
