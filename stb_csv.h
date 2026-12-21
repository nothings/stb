#ifndef STB_CSV_H
#define STB_CSV_H

#ifndef STB_CSV_SIZE_T
#define STB_CSV_SIZE_T unsigned int
#endif // STB_CSV_SIZE_T

#ifndef STB_CSV_MAX_ROWS
#define STB_CSV_MAX_ROWS 64
#endif // STB_CSV_MAX_ROWS

#ifndef STB_CSV_MAX_FIELDS
#define STB_CSV_MAX_FIELDS 16
#endif // STB_CSV_MAX_FIELDS

#ifndef STB_CSV_MAX_FIELD_SIZE
#define STB_CSV_MAX_FIELD_SIZE 256
#endif // STB_CSV_MAX_FIELD_SIZE

typedef struct stb_csv_row_t {
    unsigned int field_count;
    char fields[STB_CSV_MAX_FIELDS][STB_CSV_MAX_FIELD_SIZE];
} stb_csv_row_t;

typedef struct stb_csv_t {
    unsigned int row_count;
    stb_csv_row_t rows[STB_CSV_MAX_ROWS];
} stb_csv_t;

int stb_csv_parse(const char *raw, stb_csv_t *csv);

#ifdef STB_CSV_IMPLEMENTATION

int stb_csv_parse(const char *raw, stb_csv_t *csv) {
    *csv = (stb_csv_t) {0};

    stb_csv_row_t *row = &csv->rows[csv->row_count];
    char *field = row->fields[row->field_count];

    STB_CSV_SIZE_T field_len = 0;
    int in_escaped = 0;

    while (*raw) {
        const char c = *raw;
        const char next = *(raw + 1);

        raw++;

        if (field_len == 0 && c == '"') {
            in_escaped = 1;
            continue;
        }

        if (in_escaped && c == '"') {
            if (next == '"') {
                raw++;
            } else {
                in_escaped = 0;
                continue;
            }
        }

        if (!in_escaped && c == '\r' && next == '\n') {
            raw++;

            field[field_len] = 0;
            field_len = 0;

            if (csv->row_count == STB_CSV_MAX_ROWS - 1) {
                return 0;
            }

            row->field_count++;
            csv->row_count++;

            row = &csv->rows[csv->row_count];
            field = row->fields[row->field_count];
            continue;
        }

        if (!in_escaped && c == ',') {
            field[field_len] = 0;
            field_len = 0;

            if (row->field_count == STB_CSV_MAX_FIELDS - 1) {
                return 0;
            }

            row->field_count++;

            field = row->fields[row->field_count];
            continue;
        }

        if (field_len == STB_CSV_MAX_FIELD_SIZE - 1) {
            return 0;
        }

        field[field_len++] = c;
    }

    if (field_len) {
        field[field_len] = 0;
        row->field_count++;
    }

    if (row->field_count) {
        csv->row_count++;
    }

    return 1;
}

#endif // STB_CSV_IMPLEMENTATION
#endif // STB_CSV_H