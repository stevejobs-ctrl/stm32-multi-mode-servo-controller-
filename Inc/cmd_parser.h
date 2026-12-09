#ifndef CMD_PARSER_H_
#define CMD_PARSER_H_

#include <stdint.h>
#include <stdbool.h>

#define CMD_MAX_LINE_LEN    64U

/* Function Prototypes */
void CmdParser_Init(void);
void CmdParser_Process(bool computer_mode_active, uint8_t *out_angle, bool *angle_updated);

#endif /* CMD_PARSER_H_ */
