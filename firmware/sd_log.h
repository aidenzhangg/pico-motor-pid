// sd_log.h - Writes the log into a file called LOG.CSV on a FAT32 microSD card.
//
// The file must already exist (make it with tools/sd_log.py prepare). This code
// only overwrites that file's contents and never changes the card's folders or
// free-space tables, so it can't damage other files.

#ifndef SD_LOG_H
#define SD_LOG_H

const char *sd_log_open(void);       // NULL if it worked, or what went wrong
void sd_log_write(const char *text);
void sd_log_close(void);             // writes what's left plus an end marker

#endif // SD_LOG_H
