/*
 * ESP32-S3 键盘库 - 和弦并击实现 (基于亚伟速录按键说明)
 *
 * 单手 12 键：A N I G D / O E U W Z / B X
 *
 * 两种输入方式：
 *   a) 一键并击 (DIRECT)：多键同按 -> 查表直接输出 (最快)
 *   b) 两声并击 (SEQUENTIAL)：第一击(声母) -> 第二击(韵母) -> 合并输出
 */

#include "jianpan_chord.h"
#include <string.h>
#include <stddef.h>
#include <stdio.h>

/* ============================================================
 *  数据结构
 * ============================================================ */
typedef struct {
    uint16_t mask;
    const char *str;
} chord_entry_t;

/* ============================================================
 *  一键并击映射表 (s_chord_table)
 * ============================================================ */
static const chord_entry_t s_chord_table[] = {
    {CHORD_A, "a"},
    {CHORD_O, "o"},
    {CHORD_E, "e"},
    {CHORD_I, "yi"},
    {CHORD_U, "wu"},
    {CHORD_I | CHORD_U, "yu"},
    {CHORD_I | CHORD_O, "ai"},
    {CHORD_A | CHORD_O, "ao"},
    {CHORD_E | CHORD_O, "ou"},
    {CHORD_A | CHORD_N, "an"},
    {CHORD_N, "en"},
    {CHORD_N | CHORD_O, "ang"},
    {CHORD_E | CHORD_N, "eng"},
    {CHORD_E | CHORD_X, "er"},
    {CHORD_A | CHORD_I, "ya"},
    {CHORD_A | CHORD_U, "wa"},
    {CHORD_A | CHORD_I | CHORD_O, "yao"},
    {CHORD_E | CHORD_I | CHORD_O, "yu"},
    {CHORD_A | CHORD_I | CHORD_N, "yan"},
    {CHORD_A | CHORD_N | CHORD_U, "wan"},
    {CHORD_A | CHORD_I | CHORD_N | CHORD_U, "yan"},
    {CHORD_I | CHORD_N, "yin"},
    {CHORD_N | CHORD_U, "wen"},
    {CHORD_I | CHORD_N | CHORD_O, "yang"},
    {CHORD_N | CHORD_O | CHORD_U, "wang"},
    {CHORD_E | CHORD_I | CHORD_O | CHORD_U, "yong"},
    {CHORD_E | CHORD_O | CHORD_U, "weng"},
    {CHORD_E | CHORD_I | CHORD_N, "ying"},
    {CHORD_E | CHORD_I | CHORD_U, "ye"},
    {CHORD_A | CHORD_E, "yo"},
    {CHORD_E | CHORD_I, "ye"},
    {CHORD_I | CHORD_O | CHORD_U, "wai"},
    {CHORD_E | CHORD_U, "wei"},
    {CHORD_A | CHORD_B, "ba"},
    {CHORD_B | CHORD_O, "bo"},
    {CHORD_B | CHORD_E, "bei"},
    {CHORD_B | CHORD_I, "bi"},
    {CHORD_B | CHORD_U, "bu"},
    {CHORD_B | CHORD_I | CHORD_O, "bai"},
    {CHORD_A | CHORD_B | CHORD_O, "bao"},
    {CHORD_A | CHORD_B | CHORD_N, "ban"},
    {CHORD_B | CHORD_N, "ben"},
    {CHORD_B | CHORD_N | CHORD_O, "bang"},
    {CHORD_B | CHORD_E | CHORD_N, "beng"},
    {CHORD_A | CHORD_B | CHORD_I | CHORD_O, "biao"},
    {CHORD_A | CHORD_B | CHORD_I | CHORD_N, "bian"},
    {CHORD_B | CHORD_I | CHORD_N, "bin"},
    {CHORD_B | CHORD_E | CHORD_I | CHORD_N, "bing"},
    {CHORD_B | CHORD_E | CHORD_I, "bie"},
    {CHORD_A | CHORD_B | CHORD_G, "pa"},
    {CHORD_B | CHORD_G | CHORD_O, "po"},
    {CHORD_B | CHORD_E | CHORD_G, "pei"},
    {CHORD_B | CHORD_G | CHORD_I, "pi"},
    {CHORD_B | CHORD_G | CHORD_U, "pu"},
    {CHORD_B | CHORD_G | CHORD_I | CHORD_O, "pai"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_O, "pao"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_O, "pou"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_N, "pan"},
    {CHORD_B | CHORD_G | CHORD_N, "pen"},
    {CHORD_B | CHORD_G | CHORD_N | CHORD_O, "pang"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_N, "peng"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_I | CHORD_O, "piao"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_I | CHORD_N, "pian"},
    {CHORD_B | CHORD_G | CHORD_I | CHORD_N, "pin"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_I | CHORD_N, "ping"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_I, "pie"},
    {CHORD_A | CHORD_B | CHORD_X, "ma"},
    {CHORD_B | CHORD_O | CHORD_X, "mo"},
    {CHORD_B | CHORD_E | CHORD_X, "me"},
    {CHORD_B | CHORD_I | CHORD_X, "mi"},
    {CHORD_B | CHORD_U | CHORD_X, "mu"},
    {CHORD_B | CHORD_I | CHORD_O | CHORD_X, "mai"},
    {CHORD_A | CHORD_B | CHORD_O | CHORD_X, "mao"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_X, "mou"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_X, "man"},
    {CHORD_B | CHORD_N | CHORD_X, "men"},
    {CHORD_B | CHORD_N | CHORD_O | CHORD_X, "mang"},
    {CHORD_B | CHORD_E | CHORD_N | CHORD_X, "meng"},
    {CHORD_A | CHORD_B | CHORD_I | CHORD_O | CHORD_X, "miao"},
    {CHORD_B | CHORD_E | CHORD_I | CHORD_O | CHORD_X, "miu"},
    {CHORD_A | CHORD_B | CHORD_I | CHORD_N | CHORD_X, "mian"},
    {CHORD_B | CHORD_I | CHORD_N | CHORD_X, "min"},
    {CHORD_B | CHORD_E | CHORD_I | CHORD_N | CHORD_X, "ming"},
    {CHORD_B | CHORD_E | CHORD_I | CHORD_X, "mie"},
    {CHORD_A | CHORD_B | CHORD_U | CHORD_X, "fa"},
    {CHORD_B | CHORD_O | CHORD_U | CHORD_X, "fo"},
    {CHORD_B | CHORD_E | CHORD_U | CHORD_X, "fei"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_U | CHORD_X, "fou"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_U | CHORD_X, "fan"},
    {CHORD_B | CHORD_N | CHORD_U | CHORD_X, "fen"},
    {CHORD_B | CHORD_N | CHORD_O | CHORD_U | CHORD_X, "fang"},
    {CHORD_B | CHORD_E | CHORD_N | CHORD_U | CHORD_X, "feng"},
    {CHORD_A | CHORD_D, "da"},
    {CHORD_D | CHORD_O, "duo"},
    {CHORD_D | CHORD_E, "de"},
    {CHORD_D | CHORD_I, "di"},
    {CHORD_D | CHORD_U, "du"},
    {CHORD_D | CHORD_I | CHORD_O, "dai"},
    {CHORD_A | CHORD_D | CHORD_O, "dao"},
    {CHORD_D | CHORD_E | CHORD_O, "dou"},
    {CHORD_A | CHORD_D | CHORD_N, "dan"},
    {CHORD_D | CHORD_N, "den"},
    {CHORD_D | CHORD_N | CHORD_O, "dang"},
    {CHORD_D | CHORD_E | CHORD_N, "deng"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_O, "diao"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_O, "diu"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_N, "dian"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_U, "duan"},
    {CHORD_D | CHORD_N | CHORD_U, "dun"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_U, "dong"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_N, "ding"},
    {CHORD_D | CHORD_E | CHORD_I, "die"},
    {CHORD_D | CHORD_E | CHORD_U, "dui"},
    {CHORD_A | CHORD_B | CHORD_D, "ta"},
    {CHORD_B | CHORD_D | CHORD_O, "tuo"},
    {CHORD_B | CHORD_D | CHORD_E, "te"},
    {CHORD_B | CHORD_D | CHORD_I, "ti"},
    {CHORD_B | CHORD_D | CHORD_U, "tu"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_O, "tai"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_O, "tao"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O, "tou"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N, "tan"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_O, "tang"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_N, "teng"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_I | CHORD_O, "tiao"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_I | CHORD_N, "tian"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N | CHORD_U, "tuan"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_U, "tun"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O | CHORD_U, "tong"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I | CHORD_N, "ting"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I, "tie"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_U, "tui"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_X, "na"},
    {CHORD_B | CHORD_D | CHORD_O | CHORD_X, "nuo"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_X, "ne"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_X, "ni"},
    {CHORD_B | CHORD_D | CHORD_U | CHORD_X, "nu"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_U | CHORD_X, "nv"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_O | CHORD_X, "nai"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_O | CHORD_X, "nao"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O | CHORD_X, "nou"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N | CHORD_X, "nan"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_X, "nen"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_O | CHORD_X, "nang"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_N | CHORD_X, "neng"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_I | CHORD_O | CHORD_X, "niao"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I | CHORD_O | CHORD_X, "niu"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_I | CHORD_N | CHORD_X, "nian"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N | CHORD_U | CHORD_X, "nuan"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_N | CHORD_X, "nin"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_U | CHORD_X, "nun"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_N | CHORD_O | CHORD_X, "niang"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O | CHORD_U | CHORD_X, "nong"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I | CHORD_N | CHORD_X, "ning"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I | CHORD_U | CHORD_X, "nve"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_I | CHORD_X, "nie"},
    {CHORD_A | CHORD_D | CHORD_X, "la"},
    {CHORD_D | CHORD_O | CHORD_X, "luo"},
    {CHORD_D | CHORD_E | CHORD_X, "le"},
    {CHORD_D | CHORD_I | CHORD_X, "li"},
    {CHORD_D | CHORD_U | CHORD_X, "lu"},
    {CHORD_D | CHORD_I | CHORD_U | CHORD_X, "lv"},
    {CHORD_D | CHORD_I | CHORD_O | CHORD_X, "lai"},
    {CHORD_A | CHORD_D | CHORD_O | CHORD_X, "lao"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_X, "lou"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_X, "lan"},
    {CHORD_D | CHORD_N | CHORD_O | CHORD_X, "lang"},
    {CHORD_D | CHORD_E | CHORD_N | CHORD_X, "leng"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_X, "lia"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_O | CHORD_X, "liao"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_O | CHORD_X, "liu"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_N | CHORD_X, "lian"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_U | CHORD_X, "luan"},
    {CHORD_A | CHORD_D | CHORD_I | CHORD_N | CHORD_U | CHORD_X, "lvan"},
    {CHORD_D | CHORD_I | CHORD_N | CHORD_X, "lin"},
    {CHORD_D | CHORD_N | CHORD_U | CHORD_X, "lun"},
    {CHORD_D | CHORD_I | CHORD_N | CHORD_O | CHORD_X, "liang"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_U | CHORD_X, "long"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_N | CHORD_X, "ling"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_U | CHORD_X, "lve"},
    {CHORD_D | CHORD_E | CHORD_I | CHORD_X, "lie"},
    {CHORD_A | CHORD_G, "ga"},
    {CHORD_G | CHORD_O, "guo"},
    {CHORD_E | CHORD_G, "ge"},
    {CHORD_G | CHORD_U, "gu"},
    {CHORD_G | CHORD_I | CHORD_O, "gai"},
    {CHORD_A | CHORD_G | CHORD_O, "gao"},
    {CHORD_E | CHORD_G | CHORD_O, "gou"},
    {CHORD_A | CHORD_G | CHORD_N, "gan"},
    {CHORD_G | CHORD_N, "gen"},
    {CHORD_G | CHORD_N | CHORD_O, "gang"},
    {CHORD_E | CHORD_G | CHORD_N, "geng"},
    {CHORD_A | CHORD_G | CHORD_U, "gua"},
    {CHORD_A | CHORD_G | CHORD_N | CHORD_U, "guan"},
    {CHORD_G | CHORD_N | CHORD_U, "gun"},
    {CHORD_G | CHORD_N | CHORD_O | CHORD_U, "guang"},
    {CHORD_E | CHORD_G | CHORD_O | CHORD_U, "gong"},
    {CHORD_G | CHORD_I | CHORD_O | CHORD_U, "guai"},
    {CHORD_E | CHORD_G | CHORD_U, "gui"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_X, "ka"},
    {CHORD_B | CHORD_G | CHORD_O | CHORD_X, "kuo"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_X, "ke"},
    {CHORD_B | CHORD_G | CHORD_U | CHORD_X, "ku"},
    {CHORD_B | CHORD_G | CHORD_I | CHORD_O | CHORD_X, "kai"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_O | CHORD_X, "kao"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_O | CHORD_X, "kou"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_N | CHORD_X, "kan"},
    {CHORD_B | CHORD_G | CHORD_N | CHORD_X, "ken"},
    {CHORD_B | CHORD_G | CHORD_N | CHORD_O | CHORD_X, "kang"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_N | CHORD_X, "keng"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_U | CHORD_X, "kua"},
    {CHORD_A | CHORD_B | CHORD_G | CHORD_N | CHORD_U | CHORD_X, "kuan"},
    {CHORD_B | CHORD_G | CHORD_N | CHORD_U | CHORD_X, "kun"},
    {CHORD_B | CHORD_G | CHORD_N | CHORD_O | CHORD_U | CHORD_X, "kuang"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_O | CHORD_U | CHORD_X, "kong"},
    {CHORD_B | CHORD_G | CHORD_I | CHORD_O | CHORD_U | CHORD_X, "kuai"},
    {CHORD_B | CHORD_E | CHORD_G | CHORD_U | CHORD_X, "kui"},
    {CHORD_A | CHORD_G | CHORD_X, "ha"},
    {CHORD_G | CHORD_O | CHORD_X, "huo"},
    {CHORD_E | CHORD_G | CHORD_X, "he"},
    {CHORD_G | CHORD_U | CHORD_X, "hu"},
    {CHORD_G | CHORD_I | CHORD_O | CHORD_X, "hai"},
    {CHORD_A | CHORD_G | CHORD_O | CHORD_X, "hao"},
    {CHORD_E | CHORD_G | CHORD_O | CHORD_X, "hou"},
    {CHORD_A | CHORD_G | CHORD_N | CHORD_X, "han"},
    {CHORD_G | CHORD_N | CHORD_X, "hen"},
    {CHORD_G | CHORD_N | CHORD_O | CHORD_X, "hang"},
    {CHORD_E | CHORD_G | CHORD_N | CHORD_X, "heng"},
    {CHORD_A | CHORD_G | CHORD_U | CHORD_X, "hua"},
    {CHORD_A | CHORD_G | CHORD_N | CHORD_U | CHORD_X, "huan"},
    {CHORD_G | CHORD_N | CHORD_U | CHORD_X, "hun"},
    {CHORD_G | CHORD_N | CHORD_O | CHORD_U | CHORD_X, "huang"},
    {CHORD_E | CHORD_G | CHORD_O | CHORD_U | CHORD_X, "hong"},
    {CHORD_G | CHORD_I | CHORD_O | CHORD_U | CHORD_X, "huai"},
    {CHORD_E | CHORD_G | CHORD_U | CHORD_X, "hui"},
    {CHORD_G | CHORD_I, "ji"},
    {CHORD_G | CHORD_I | CHORD_U, "ju"},
    {CHORD_A | CHORD_G | CHORD_I, "jia"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_O, "jiao"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_O, "jiu"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_N, "jian"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_N | CHORD_U, "juan"},
    {CHORD_G | CHORD_I | CHORD_N, "jin"},
    {CHORD_G | CHORD_I | CHORD_N | CHORD_U, "jun"},
    {CHORD_G | CHORD_I | CHORD_N | CHORD_O, "jiang"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_O | CHORD_U, "jiong"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_N, "jing"},
    {CHORD_E | CHORD_G | CHORD_I, "jie"},
    {CHORD_G | CHORD_I | CHORD_X, "qi"},
    {CHORD_G | CHORD_I | CHORD_U | CHORD_X, "qu"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_X, "qia"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_O | CHORD_X, "qiao"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_O | CHORD_X, "qiu"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_N | CHORD_X, "qian"},
    {CHORD_A | CHORD_G | CHORD_I | CHORD_N | CHORD_U | CHORD_X, "quan"},
    {CHORD_G | CHORD_I | CHORD_N | CHORD_X, "qin"},
    {CHORD_G | CHORD_I | CHORD_N | CHORD_U | CHORD_X, "qun"},
    {CHORD_G | CHORD_I | CHORD_N | CHORD_O | CHORD_X, "qiang"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_O | CHORD_U | CHORD_X, "qiong"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_N | CHORD_X, "qing"},
    {CHORD_E | CHORD_G | CHORD_I | CHORD_X, "qie"},
    {CHORD_I | CHORD_X, "xi"},
    {CHORD_I | CHORD_U | CHORD_X, "xu"},
    {CHORD_A | CHORD_I | CHORD_X, "xia"},
    {CHORD_A | CHORD_I | CHORD_O | CHORD_X, "xiao"},
    {CHORD_E | CHORD_I | CHORD_O | CHORD_X, "xiu"},
    {CHORD_A | CHORD_I | CHORD_N | CHORD_X, "xian"},
    {CHORD_A | CHORD_I | CHORD_N | CHORD_U | CHORD_X, "xuan"},
    {CHORD_I | CHORD_N | CHORD_X, "xin"},
    {CHORD_I | CHORD_N | CHORD_U | CHORD_X, "xun"},
    {CHORD_I | CHORD_N | CHORD_O | CHORD_X, "xiang"},
    {CHORD_E | CHORD_I | CHORD_O | CHORD_U | CHORD_X, "xiong"},
    {CHORD_E | CHORD_I | CHORD_N | CHORD_X, "xing"},
    {CHORD_E | CHORD_I | CHORD_X, "xie"},
    {CHORD_A | CHORD_Z, "zha"},
    {CHORD_O | CHORD_Z, "zhuo"},
    {CHORD_E | CHORD_Z, "zhe"},
    {CHORD_I | CHORD_Z, "zhi"},
    {CHORD_U | CHORD_Z, "zhu"},
    {CHORD_I | CHORD_O | CHORD_Z, "zhai"},
    {CHORD_A | CHORD_O | CHORD_Z, "zhao"},
    {CHORD_E | CHORD_O | CHORD_Z, "zhou"},
    {CHORD_A | CHORD_N | CHORD_Z, "zhan"},
    {CHORD_N | CHORD_Z, "zhen"},
    {CHORD_N | CHORD_O | CHORD_Z, "zhang"},
    {CHORD_E | CHORD_N | CHORD_Z, "zheng"},
    {CHORD_A | CHORD_U | CHORD_Z, "zhua"},
    {CHORD_A | CHORD_N | CHORD_U | CHORD_Z, "zhuan"},
    {CHORD_N | CHORD_U | CHORD_Z, "zhun"},
    {CHORD_E | CHORD_O | CHORD_U | CHORD_Z, "zhong"},
    {CHORD_I | CHORD_O | CHORD_U | CHORD_Z, "zhuai"},
    {CHORD_E | CHORD_U | CHORD_Z, "zhui"},
    {CHORD_A | CHORD_B | CHORD_Z, "cha"},
    {CHORD_B | CHORD_O | CHORD_Z, "chuo"},
    {CHORD_B | CHORD_E | CHORD_Z, "che"},
    {CHORD_B | CHORD_I | CHORD_Z, "chi"},
    {CHORD_B | CHORD_U | CHORD_Z, "chu"},
    {CHORD_B | CHORD_I | CHORD_O | CHORD_Z, "chai"},
    {CHORD_A | CHORD_B | CHORD_O | CHORD_Z, "chao"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_Z, "chou"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_Z, "chan"},
    {CHORD_B | CHORD_N | CHORD_Z, "chen"},
    {CHORD_B | CHORD_N | CHORD_O | CHORD_Z, "chang"},
    {CHORD_B | CHORD_E | CHORD_N | CHORD_Z, "cheng"},
    {CHORD_A | CHORD_B | CHORD_U | CHORD_Z, "chua"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_U | CHORD_Z, "chuan"},
    {CHORD_B | CHORD_N | CHORD_U | CHORD_Z, "chun"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_U | CHORD_Z, "chong"},
    {CHORD_B | CHORD_I | CHORD_O | CHORD_U | CHORD_Z, "chuai"},
    {CHORD_B | CHORD_E | CHORD_U | CHORD_Z, "chui"},
    {CHORD_A | CHORD_X | CHORD_Z, "sha"},
    {CHORD_O | CHORD_X | CHORD_Z, "shuo"},
    {CHORD_E | CHORD_X | CHORD_Z, "she"},
    {CHORD_I | CHORD_X | CHORD_Z, "shi"},
    {CHORD_U | CHORD_X | CHORD_Z, "shu"},
    {CHORD_I | CHORD_O | CHORD_X | CHORD_Z, "shai"},
    {CHORD_A | CHORD_O | CHORD_X | CHORD_Z, "shao"},
    {CHORD_E | CHORD_O | CHORD_X | CHORD_Z, "shou"},
    {CHORD_A | CHORD_N | CHORD_X | CHORD_Z, "shan"},
    {CHORD_N | CHORD_X | CHORD_Z, "shen"},
    {CHORD_N | CHORD_O | CHORD_X | CHORD_Z, "shang"},
    {CHORD_E | CHORD_N | CHORD_X | CHORD_Z, "sheng"},
    {CHORD_A | CHORD_U | CHORD_X | CHORD_Z, "shua"},
    {CHORD_A | CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "shuan"},
    {CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "shun"},
    {CHORD_I | CHORD_O | CHORD_U | CHORD_X | CHORD_Z, "shuai"},
    {CHORD_E | CHORD_U | CHORD_X | CHORD_Z, "shui"},
    {CHORD_B | CHORD_O | CHORD_X | CHORD_Z, "ruo"},
    {CHORD_B | CHORD_E | CHORD_X | CHORD_Z, "re"},
    {CHORD_B | CHORD_I | CHORD_X | CHORD_Z, "ri"},
    {CHORD_B | CHORD_U | CHORD_X | CHORD_Z, "ru"},
    {CHORD_A | CHORD_B | CHORD_O | CHORD_X | CHORD_Z, "rao"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_X | CHORD_Z, "rou"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_X | CHORD_Z, "ran"},
    {CHORD_B | CHORD_N | CHORD_X | CHORD_Z, "ren"},
    {CHORD_B | CHORD_N | CHORD_O | CHORD_X | CHORD_Z, "rang"},
    {CHORD_B | CHORD_E | CHORD_N | CHORD_X | CHORD_Z, "reng"},
    {CHORD_A | CHORD_B | CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "ruan"},
    {CHORD_B | CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "run"},
    {CHORD_B | CHORD_E | CHORD_O | CHORD_U | CHORD_X | CHORD_Z, "rong"},
    {CHORD_B | CHORD_E | CHORD_U | CHORD_X | CHORD_Z, "rui"},
    {CHORD_A | CHORD_D | CHORD_Z, "za"},
    {CHORD_D | CHORD_O | CHORD_Z, "zuo"},
    {CHORD_D | CHORD_E | CHORD_Z, "ze"},
    {CHORD_D | CHORD_I | CHORD_Z, "zi"},
    {CHORD_D | CHORD_U | CHORD_Z, "zu"},
    {CHORD_D | CHORD_I | CHORD_O | CHORD_Z, "zai"},
    {CHORD_A | CHORD_D | CHORD_O | CHORD_Z, "zao"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_Z, "zou"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_Z, "zan"},
    {CHORD_D | CHORD_N | CHORD_Z, "zen"},
    {CHORD_D | CHORD_N | CHORD_O | CHORD_Z, "zang"},
    {CHORD_D | CHORD_E | CHORD_N | CHORD_Z, "zeng"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_U | CHORD_Z, "zuan"},
    {CHORD_D | CHORD_N | CHORD_U | CHORD_Z, "zun"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_U | CHORD_Z, "zong"},
    {CHORD_D | CHORD_E | CHORD_U | CHORD_Z, "zui"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_Z, "ca"},
    {CHORD_B | CHORD_D | CHORD_O | CHORD_Z, "cuo"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_Z, "ce"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_Z, "ci"},
    {CHORD_B | CHORD_D | CHORD_U | CHORD_Z, "cu"},
    {CHORD_B | CHORD_D | CHORD_I | CHORD_O | CHORD_Z, "cai"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_O | CHORD_Z, "cao"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O | CHORD_Z, "cou"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N | CHORD_Z, "can"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_Z, "cen"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_O | CHORD_Z, "cang"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_N | CHORD_Z, "ceng"},
    {CHORD_A | CHORD_B | CHORD_D | CHORD_N | CHORD_U | CHORD_Z, "cuan"},
    {CHORD_B | CHORD_D | CHORD_N | CHORD_U | CHORD_Z, "cun"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_O | CHORD_U | CHORD_Z, "cong"},
    {CHORD_B | CHORD_D | CHORD_E | CHORD_U | CHORD_Z, "cui"},
    {CHORD_A | CHORD_D | CHORD_X | CHORD_Z, "sa"},
    {CHORD_D | CHORD_O | CHORD_X | CHORD_Z, "suo"},
    {CHORD_D | CHORD_E | CHORD_X | CHORD_Z, "se"},
    {CHORD_D | CHORD_I | CHORD_X | CHORD_Z, "si"},
    {CHORD_D | CHORD_U | CHORD_X | CHORD_Z, "su"},
    {CHORD_D | CHORD_I | CHORD_O | CHORD_X | CHORD_Z, "sai"},
    {CHORD_A | CHORD_D | CHORD_O | CHORD_X | CHORD_Z, "sao"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_X | CHORD_Z, "sou"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_X | CHORD_Z, "san"},
    {CHORD_D | CHORD_N | CHORD_X | CHORD_Z, "sen"},
    {CHORD_D | CHORD_N | CHORD_O | CHORD_X | CHORD_Z, "sang"},
    {CHORD_D | CHORD_E | CHORD_N | CHORD_X | CHORD_Z, "seng"},
    {CHORD_A | CHORD_D | CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "suan"},
    {CHORD_D | CHORD_N | CHORD_U | CHORD_X | CHORD_Z, "sun"},
    {CHORD_D | CHORD_E | CHORD_O | CHORD_U | CHORD_X | CHORD_Z, "song"},
    {CHORD_D | CHORD_E | CHORD_U | CHORD_X | CHORD_Z, "sui"},
};
#define CHORD_TABLE_SIZE (sizeof(s_chord_table) / sizeof(s_chord_table[0]))

/* ============================================================
 *  声母映射表 (s_initial_table)
 * ============================================================ */
static const chord_entry_t s_initial_table[] = {
    {CHORD_B, "b"},
    {CHORD_B | CHORD_G, "p"},
    {CHORD_B | CHORD_X, "m"},
    {CHORD_B | CHORD_U | CHORD_X, "f"},
    {CHORD_D, "d"},
    {CHORD_B | CHORD_D, "t"},
    {CHORD_B | CHORD_D | CHORD_X, "n"},
    {CHORD_D | CHORD_X, "l"},
    {CHORD_G, "g"},
    {CHORD_B | CHORD_G | CHORD_X, "k"},
    {CHORD_G | CHORD_X, "h"},
    {CHORD_G | CHORD_I, "j"},
    {CHORD_G | CHORD_I | CHORD_X, "q"},
    {CHORD_I | CHORD_X, "x"},
    {CHORD_Z, "zh"},
    {CHORD_B | CHORD_Z, "ch"},
    {CHORD_X | CHORD_Z, "sh"},
    {CHORD_B | CHORD_X | CHORD_Z, "r"},
    {CHORD_D | CHORD_Z, "z"},
    {CHORD_B | CHORD_D | CHORD_Z, "c"},
    {CHORD_D | CHORD_X | CHORD_Z, "s"},
};
#define INITIAL_TABLE_SIZE (sizeof(s_initial_table) / sizeof(s_initial_table[0]))

/* ============================================================
 *  韵母映射表 (s_final_table)
 * ============================================================ */
static const chord_entry_t s_final_table[] = {
    {CHORD_A, "a"},
    {CHORD_O, "o"},
    {CHORD_E, "e"},
    {CHORD_I, "i"},
    {CHORD_U, "u"},
    {CHORD_I | CHORD_U, "v"},
    {CHORD_I | CHORD_O, "ai"},
    {CHORD_A | CHORD_O, "ao"},
    {CHORD_E | CHORD_O, "ou"},
    {CHORD_A | CHORD_N, "an"},
    {CHORD_N, "en"},
    {CHORD_N | CHORD_O, "ang"},
    {CHORD_E | CHORD_N, "eng"},
    {CHORD_E | CHORD_X, "er"},
    {CHORD_A | CHORD_I, "ia"},
    {CHORD_A | CHORD_U, "ua"},
    {CHORD_A | CHORD_I | CHORD_O, "iao"},
    {CHORD_E | CHORD_I | CHORD_O, "iu"},
    {CHORD_A | CHORD_I | CHORD_N, "ian"},
    {CHORD_A | CHORD_N | CHORD_U, "uan"},
    {CHORD_A | CHORD_I | CHORD_N | CHORD_U, "van"},
    {CHORD_I | CHORD_N, "in"},
    {CHORD_N | CHORD_U, "un"},
    {CHORD_I | CHORD_N | CHORD_U, "vn"},
    {CHORD_I | CHORD_N | CHORD_O, "iang"},
    {CHORD_N | CHORD_O | CHORD_U, "uang"},
    {CHORD_E | CHORD_I | CHORD_O | CHORD_U, "iong"},
    {CHORD_E | CHORD_O | CHORD_U, "ong"},
    {CHORD_E | CHORD_I | CHORD_N, "ing"},
    {CHORD_E | CHORD_I | CHORD_U, "ve"},
    {CHORD_A | CHORD_E, "yo"},
    {CHORD_E | CHORD_I, "ie"},
    {CHORD_I | CHORD_O | CHORD_U, "uai"},
    {CHORD_E | CHORD_U, "ui"},
};
#define FINAL_TABLE_SIZE (sizeof(s_final_table) / sizeof(s_final_table[0]))

/* ============================================================
 *  合法拼音音节全集
 * ============================================================ */
static const char *s_all_syllables[] = {
    "a", "ai", "an", "ang", "ao", "ba", "bai", "ban", "bang", "bao",
    "bei", "ben", "beng", "bi", "bian", "biao", "bie", "bin", "bing", "bo",
    "bu", "ca", "cai", "can", "cang", "cao", "ce", "cen", "ceng", "cha",
    "chai", "chan", "chang", "chao", "che", "chen", "cheng", "chi", "chong", "chou",
    "chu", "chua", "chuai", "chuan", "chui", "chun", "chuo", "ci", "cong", "cou",
    "cu", "cuan", "cui", "cun", "cuo", "da", "dai", "dan", "dang", "dao",
    "de", "dei", "den", "deng", "di", "dian", "diao", "die", "ding", "diu",
    "dong", "dou", "du", "duan", "dui", "dun", "duo", "e", "ei", "en",
    "eng", "er", "fa", "fan", "fang", "fei", "fen", "feng", "fo", "fou",
    "fu", "ga", "gai", "gan", "gang", "gao", "ge", "gei", "gen", "geng",
    "gong", "gou", "gu", "gua", "guai", "guan", "guang", "gui", "gun", "guo",
    "ha", "hai", "han", "hang", "hao", "he", "hei", "hen", "heng", "hong",
    "hou", "hu", "hua", "huai", "huan", "huang", "hui", "hun", "huo", "ji",
    "jia", "jian", "jiang", "jiao", "jie", "jin", "jing", "jiong", "jiu", "ju",
    "juan", "jue", "jun", "ka", "kai", "kan", "kang", "kao", "ke", "kei",
    "ken", "keng", "kong", "kou", "ku", "kua", "kuai", "kuan", "kuang", "kui",
    "kun", "kuo", "la", "lai", "lan", "lang", "lao", "le", "lei", "leng",
    "li", "lia", "lian", "liang", "liao", "lie", "lin", "ling", "liu", "long",
    "lou", "lu", "luan", "lun", "luo", "lv", "lvan", "lve", "ma", "mai",
    "man", "mang", "mao", "me", "mei", "men", "meng", "mi", "mian", "miao",
    "mie", "min", "ming", "miu", "mo", "mou", "mu", "na", "nai", "nan",
    "nang", "nao", "ne", "nei", "nen", "neng", "ni", "nian", "niang", "niao",
    "nie", "nin", "ning", "niu", "nong", "nou", "nu", "nuan", "nun", "nuo",
    "nv", "nve", "o", "ou", "pa", "pai", "pan", "pang", "pao", "pei",
    "pen", "peng", "pi", "pian", "piao", "pie", "pin", "ping", "po", "pou",
    "pu", "qi", "qia", "qian", "qiang", "qiao", "qie", "qin", "qing", "qiong",
    "qiu", "qu", "quan", "que", "qun", "ran", "rang", "rao", "re", "ren",
    "reng", "ri", "rong", "rou", "ru", "ruan", "rui", "run", "ruo", "sa",
    "sai", "san", "sang", "sao", "se", "sen", "seng", "sha", "shai", "shan",
    "shang", "shao", "she", "shei", "shen", "sheng", "shi", "shou", "shu", "shua",
    "shuai", "shuan", "shui", "shun", "shuo", "si", "song", "sou", "su", "suan",
    "sui", "sun", "suo", "ta", "tai", "tan", "tang", "tao", "te", "teng",
    "ti", "tian", "tiao", "tie", "ting", "tong", "tou", "tu", "tuan", "tui",
    "tun", "tuo", "wa", "wai", "wan", "wang", "wei", "wen", "weng", "wo",
    "wu", "xi", "xia", "xian", "xiang", "xiao", "xie", "xin", "xing", "xiong",
    "xiu", "xu", "xuan", "xue", "xun", "ya", "yan", "yang", "yao", "ye",
    "yi", "yin", "ying", "yo", "yong", "you", "yu", "yuan", "yue", "yun",
    "za", "zai", "zan", "zang", "zao", "ze", "zei", "zen", "zeng", "zha",
    "zhai", "zhan", "zhang", "zhao", "zhe", "zhei", "zhen", "zheng", "zhi", "zhong",
    "zhou", "zhu", "zhua", "zhuai", "zhuan", "zhui", "zhun", "zhuo", "zi", "zong",
    "zou", "zu", "zuan", "zui", "zun", "zuo",
};
#define SYLLABLE_COUNT (sizeof(s_all_syllables) / sizeof(s_all_syllables[0]))


/* ============================================================
 *  查找函数
 * ============================================================ */
static const char *chord_lookup(uint16_t mask)
{
    if (mask == 0) return NULL;
    for (int i = 0; i < (int)CHORD_TABLE_SIZE; i++) {
        if (s_chord_table[i].mask == mask) return s_chord_table[i].str;
    }
    return NULL;
}

static const char *initial_lookup(uint16_t mask)
{
    if (mask == 0) return NULL;
    for (int i = 0; i < (int)INITIAL_TABLE_SIZE; i++) {
        if (s_initial_table[i].mask == mask) return s_initial_table[i].str;
    }
    return NULL;
}

static const char *final_lookup(uint16_t mask)
{
    if (mask == 0) return NULL;
    for (int i = 0; i < (int)FINAL_TABLE_SIZE; i++) {
        if (s_final_table[i].mask == mask) return s_final_table[i].str;
    }
    return NULL;
}

static bool is_valid_syllable(const char *pinyin)
{
    for (int i = 0; i < (int)SYLLABLE_COUNT; i++) {
        if (strcmp(pinyin, s_all_syllables[i]) == 0) return true;
    }
    return false;
}

/* ============================================================
 *  运行时状态
 * ============================================================ */
#define CHORD_TIMEOUT_MS  600     /* 超时 ms（用于声母孤立时强制输出） */

static jianpan_chord_mode_t s_mode;          /* 输入模式           */
static uint16_t s_chord_mask;                /* 当前和弦 bitmask   */
static uint16_t s_chord_accumulated;         /* 单次并击过程中的累积按键 */
static jianpan_chord_cb_t s_chord_cb;        /* 和弦回调           */
static void *s_chord_user_data;              /* 回调透传数据       */
static bool s_chord_enabled;                 /* 和弦模式开关       */

/* ── SEQUENTIAL 模式专用 ── */
static const char *s_pending_init;           /* 待合并的声母字符串 */
static uint16_t s_pending_init_bits;         /* 待合并的声母 bits  */
static uint32_t s_last_key_ms;               /* 上次击键时间       */

/* ============================================================
 *  内部辅助
 * ============================================================ */
static void reset_seq_state(void)
{
    s_pending_init      = NULL;
    s_pending_init_bits = 0;
    s_last_key_ms       = 0;
}

static void fire_callback(const char *pinyin)
{
    if (s_chord_cb && pinyin && pinyin[0]) {
        s_chord_cb(pinyin, s_chord_user_data);
    }
}

static void output_and_reset(const char *pinyin)
{
    fire_callback(pinyin);
    reset_seq_state();
}

/* 尝试合并声母+韵母并输出，成功返回 true */
static bool try_combine_output(const char *init_str, const char *final_str)
{
    if (!init_str || !final_str) return false;

    char combined[16];
    int i_len = (int)strlen(init_str);
    int f_len = (int)strlen(final_str);
    if (i_len + f_len >= (int)sizeof(combined)) return false;

    memcpy(combined, init_str, i_len);
    memcpy(combined + i_len, final_str, f_len);
    combined[i_len + f_len] = '\0';

    if (is_valid_syllable(combined)) {
        fire_callback(combined);
        return true;
    }
    return false;
}

/* ============================================================
 *  和弦完成处理
 * ============================================================ */
static void on_chord_complete(uint16_t prev_mask)
{
    if (prev_mask == 0) return;

    /* 1. 一键并击模式：必须命中完整音节 */
    if (s_mode == CHORD_MODE_DIRECT) {
        const char *pinyin = chord_lookup(prev_mask);
        if (pinyin) {
            fire_callback(pinyin);
        }
        return;
    }

    /* 2. 两声并击模式 (SEQUENTIAL) */
    
    if (s_pending_init == NULL) {
        /* ── 第一击 ── */
        
        /* 优先尝试是否直接命中完整音节（一键并击或零声母） */
        const char *direct = chord_lookup(prev_mask);
        if (direct) {
            output_and_reset(direct);
            return;
        }
        
        /* 尝试作为声母 */
        const char *init = initial_lookup(prev_mask);
        if (init) {
            s_pending_init = init;
            s_pending_init_bits = prev_mask;
            s_last_key_ms = 0; /* 由 tick 更新 */
            return;
        }
        
        /* 无效击键，忽略 */
        reset_seq_state();
    } else {
        /* ── 第二击 ── */
        const char *final = final_lookup(prev_mask);
        const char *init = initial_lookup(prev_mask);
        
        if (final) {
            /* 尝试合并声母和韵母 */
            if (try_combine_output(s_pending_init, final)) {
                reset_seq_state();
            } else {
                /* 合并失败（例如拼音不合法），先输出前一个声母，再看当前键 */
                fire_callback(s_pending_init);
                s_pending_init = NULL;
                s_pending_init_bits = 0;
                
                /* 当前键能否作为新的一键并击？ */
                const char *direct = chord_lookup(prev_mask);
                if (direct) {
                    output_and_reset(direct);
                } else if (init) {
                    /* 能否作为新声母？ */
                    s_pending_init = init;
                    s_pending_init_bits = prev_mask;
                    s_last_key_ms = 0;
                } else {
                    reset_seq_state();
                }
            }
        } else if (init) {
            /* 第二击也是声母：输出上一个声母，保存新声母 */
            fire_callback(s_pending_init);
            s_pending_init = init;
            s_pending_init_bits = prev_mask;
            s_last_key_ms = 0;
        } else {
            /* 第二击无效：输出前一声母，取消状态 */
            fire_callback(s_pending_init);
            reset_seq_state();
        }
    }
}

/* ============================================================
 *  (row, col) -> chord bit
 * ============================================================ */
uint16_t jianpan_chord_rowcol_to_bit(uint8_t row, uint8_t col)
{
    /* 
     * ROW2 (row=2): col=3(A), col=4(N), col=5(I), col=6(G), col=7(D)
     * ROW3 (row=3): col=3(O), col=4(E), col=5(U), col=7(W), col=8(Z)
     * ROW4 (row=4): col=7(B), col=8(X)
     */
    switch (row) {
    case 2:
        switch (col) {
        case 3: return CHORD_A;
        case 4: return CHORD_N;
        case 5: return CHORD_I;
        case 6: return CHORD_G;
        case 7: return CHORD_D;
        default: return 0;
        }
    case 3:
        switch (col) {
        case 3: return CHORD_O;
        case 4: return CHORD_E;
        case 5: return CHORD_U;
        case 7: return CHORD_W;
        case 8: return CHORD_Z;
        default: return 0;
        }
    case 4:
        switch (col) {
        case 7: return CHORD_B;
        case 8: return CHORD_X;
        default: return 0;
        }
    default:
        return 0;
    }
}

/* ============================================================
 *  API 实现
 * ============================================================ */
void jianpan_chord_init(void)
{
    s_chord_mask    = 0;
    s_chord_accumulated = 0;
    s_chord_cb      = NULL;
    s_chord_user_data = NULL;
    s_chord_enabled = false;
    s_mode          = CHORD_MODE_DIRECT;
    reset_seq_state();
}

void jianpan_chord_register_cb(jianpan_chord_cb_t cb, void *user_data)
{
    s_chord_cb = cb;
    s_chord_user_data = user_data;
}

void jianpan_chord_process_key(uint8_t row, uint8_t col, bool pressed)
{
    if (!s_chord_enabled) return;

    uint16_t bit = jianpan_chord_rowcol_to_bit(row, col);
    if (bit == 0) {
        if (s_chord_mask != 0 && pressed) {
            s_chord_mask = 0;
            s_chord_accumulated = 0;
        }
        return;
    }

    if (pressed) {
        s_chord_mask |= bit;
        s_chord_accumulated |= bit;
    } else {
        s_chord_mask &= ~bit;
    }

    if (s_chord_mask == 0 && s_chord_accumulated != 0) {
        on_chord_complete(s_chord_accumulated);
        s_chord_accumulated = 0;
    }
}

uint16_t jianpan_chord_get_mask(void)
{
    return s_chord_mask;
}

void jianpan_chord_enable(bool enable)
{
    s_chord_enabled = enable;
    if (!enable) {
        s_chord_mask = 0;
        s_chord_accumulated = 0;
        reset_seq_state();
    }
}

bool jianpan_chord_is_enabled(void)
{
    return s_chord_enabled;
}

void jianpan_chord_set_mode(jianpan_chord_mode_t mode)
{
    s_mode = mode;
    reset_seq_state();
}

jianpan_chord_mode_t jianpan_chord_get_mode(void)
{
    return s_mode;
}

void jianpan_chord_tick(uint32_t now_ms)
{
    if (s_mode != CHORD_MODE_SEQUENTIAL) return;
    if (s_pending_init == NULL) return;

    if (s_last_key_ms == 0) {
        s_last_key_ms = now_ms;
        return;
    }

    if (now_ms - s_last_key_ms < CHORD_TIMEOUT_MS) return;

    /* 超时：强制输出当前挂起的声母 */
    fire_callback(s_pending_init);
    reset_seq_state();
}

void jianpan_chord_cancel(void)
{
    reset_seq_state();
}
