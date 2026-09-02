#ifndef LEAN_DATA_SOURCE_H
#define LEAN_DATA_SOURCE_H

typedef struct {
    float lean_deg;   /* 0 = upright, + = leaned right, - = leaned left */
} lean_sample_t;

/* Each target (sim / esp32) provides its own .c file implementing these two,
 * same pattern as data_source.h for the G-G diagram. */
void lean_data_source_init(void);
lean_sample_t lean_data_source_read(void);

#endif /* LEAN_DATA_SOURCE_H */
