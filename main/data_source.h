#ifndef DATA_SOURCE_H
#define DATA_SOURCE_H

typedef struct {
    float lateral_g;   /* + = right-hand corner */
    float long_g;      /* + = accelerating, - = braking */
} accel_sample_t;

/* Each target (sim / esp32) provides its own .c file implementing these two. */
void data_source_init(void);
accel_sample_t data_source_read(void);

#endif /* DATA_SOURCE_H */
