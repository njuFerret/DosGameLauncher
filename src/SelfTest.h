#pragma once

/**
 * @brief 无头全链路自检（命令行 --selftest 触发），在 exe 旁写 selftest.log。
 * @return 全部通过返回 0。
 */
int runSelfTest();
