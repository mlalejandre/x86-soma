/* SOMA_369_OFICINA: imitacion de llm.h para las pruebas en el anfitrion */
#include <stdint.h>
extern char llm_last_error[200];
int llm_chat_ex(const char *system, const char *prompt, const void *img, int nimg, int max_tokens, char *reply_out, uint32_t reply_max, uint32_t timeout_ms);
void llm_trace_tag(const char *tag);
