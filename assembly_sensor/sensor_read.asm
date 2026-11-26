; sensor_stats.asm
;
; Description:
;   Reads raw sensor data from "sensor_readings.txt", extracts newline-delimited
;   records, validates that each record represents an integer in [0, 100], and
;   outputs summary statistics (total, valid, invalid, sum, min, max) to stdout.
;
; Architecture & ABI:
;   Assembler : NASM
;   Platform  : Linux x86-64 (System V AMD64 syscall convention; no libc)

global _start

BUF_SIZE equ 65536              ; Maximum file buffer capacity (64 KiB)

section .data
filename    db "sensor_readings.txt", 0
msg_total   db "Total records: ", 0
msg_valid   db "Valid measurements: ", 0
msg_invalid db "Invalid measurements: ", 0
msg_sum     db "Sum of valid measurements: ", 0
msg_min     db "Minimum measurement: ", 0
msg_max     db "Maximum measurement: ", 0
msg_na      db "N/A", 0
msg_nl      db 10, 0
err_open    db "Error: cannot open sensor_readings.txt", 10, 0
err_read    db "Error: cannot read sensor_readings.txt", 10, 0

; Statistical accumulators (64-bit unsigned integers)
total       dq 0                ; Total number of lines/records encountered
valid       dq 0                ; Count of lines passing all validation rules
invalid     dq 0                ; Count of malformed, empty, or out-of-range lines
sum         dq 0                ; Running total of all valid sensor readings
min         dq 101              ; Sentinel above max valid value (100) so first valid reading overwrites it
max         dq 0                ; Sentinel at min valid value (0) so any valid reading updates it

section .bss
fd          resq 1              ; File descriptor returned by sys_open
buffer      resb BUF_SIZE       ; Raw byte buffer holding file contents
numbuf      resb 21             ; Scratch buffer for uint64-to-ASCII conversion (20 digits + sign/pad)

section .text


; Register Allocation Strategy (Character Scanning Loop):
;   rsi = Read cursor pointing to the current byte in `buffer`
;   rcx = Remaining unread byte counter (loop termination control)
;   r8  = Parsed numeric accumulator for the current line
;   r9  = Digit counter for the current line (distinguishes "0" from empty line)
;   r10 = Validation error flag (0 = valid so far, 1 = invalid character or >100)
;   r11 = Non-empty line state flag (1 = at least one byte seen since last LF)
;   r12 = Total byte count read from disk
; ------------------------------------------------------------------------------
_start:
    ; 1. FILE OPENING AND READING OPERATIONS

    ; Invoke sys_open(const char *pathname, int flags, mode_t mode)
    ; Syscall 2: Opens "sensor_readings.txt" in read-only mode (O_RDONLY = 0).
    mov     rax, 2              ; rax = 2 (sys_open)
    lea     rdi, [filename]     ; rdi = pointer to null-terminated filename
    xor     esi, esi            ; rsi = 0 (O_RDONLY)
    xor     edx, edx            ; rdx = 0 (mode unused when not creating a file)
    syscall                     ; Kernel returns file descriptor in rax (or -errno)
    test    rax, rax            ; Set Sign Flag (SF) if rax < 0
    js      open_error          ; Conditional branch: jump if open failed (negative fd)
    mov     [fd], rax           ; Persist valid file descriptor in memory

    ; Invoke sys_read(unsigned int fd, char *buf, size_t count)
    ; Syscall 0: Reads up to BUF_SIZE bytes from the open file into `buffer`.
    mov     rdi, rax            ; rdi = open file descriptor
    xor     eax, eax            ; rax = 0 (sys_read)
    lea     rsi, [buffer]       ; rsi = destination buffer address
    mov     edx, BUF_SIZE       ; rdx = maximum bytes to read (65536)
    syscall                     ; Kernel returns bytes read in rax (or -errno)
    test    rax, rax            ; Check if return value is negative
    js      read_error          ; Conditional branch: handle I/O read failure
    mov     r12, rax            ; Store actual byte count read (0 indicates empty file)

    ; Invoke sys_close(unsigned int fd)
    ; Syscall 3: Release kernel file descriptor immediately after buffering data.
    mov     rax, 3              ; rax = 3 (sys_close)
    mov     rdi, [fd]           ; rdi = file descriptor to close
    syscall

    ; 2. RECORD EXTRACTION & CHARACTER SCANNING LOOP
    ; Initialize loop pointers and per-record parser state registers
    lea     rsi, [buffer]       ; Point rsi to start of buffered file data
    mov     rcx, r12            ; Set loop counter to total bytes read
    xor     r8, r8              ; Reset current line numeric value = 0
    xor     r9, r9              ; Reset current line digit count = 0
    xor     r10, r10            ; Reset invalid flag = 0
    xor     r11, r11            ; Reset line-started flag = 0

; Primary byte-by-byte processing loop
next_char:
    test    rcx, rcx            ; Check if remaining byte count (rcx) == 0
    jz      end_of_data         ; Conditional branch: exit loop when buffer is exhausted
    movzx   eax, byte [rsi]     ; Zero-extend current ASCII byte into 32-bit eax
    inc     rsi                 ; Advance read cursor to next byte
    dec     rcx                 ; Decrement remaining byte counter

    ; Record boundary detection: Line Feed (ASCII 10 / '\n') terminates a record
    cmp     al, 10              ; Compare current byte against LF
    je      end_of_line         ; Conditional branch: finalize record upon newline

    mov     r11, 1              ; Mark that the current line contains at least 1 byte

    ; Windows/DOS compatibility: Ignore Carriage Return (ASCII 13 / '\r')
    cmp     al, 13              ; Compare current byte against CR
    je      next_char           ; Conditional branch: skip CR without invalidating line

    ; 3. NUMERIC CONVERSION AND VALIDATION
    ; Range-check ASCII character to verify it falls within '0' (48) .. '9' (57)
    cmp     al, '0'             ; compare to see if byte below ASCII '0'?
    jb      not_digit           ; Unsigned below jump: reject non-digit characters
    cmp     al, '9'             ; compare to see if byte above ASCII '9'?
    ja      not_digit           ; Unsigned above jump: reject non-digit characters

    ; Short-circuit parsing if an earlier character already invalidated this line
    test    r10, r10            ; Check if invalid flag is already set
    jnz     next_char           ; Keep consuming bytes until LF without updating value

    ; Base-10 positional accumulation: value = (value * 10) + (char - '0')
    sub     eax, '0'            ; Convert ASCII digit ('0'-'9') to integer (0-9)
    imul    r8, r8, 10          ; Shift existing accumulated value left by one decimal place
    add     r8, rax             ; Add newly parsed units digit
    inc     r9                  ; Increment count of valid digits parsed on this line

    ; Upper-bound domain validation: sensor readings must not exceed 100
    cmp     r8, 100             ; Compare accumulated integer against upper bound (100)
    jbe     next_char           ; Conditional branch: continue if value <= 100
    mov     r10, 1              ; Mark line invalid if value > 100
    jmp     next_char           ; Continue scanning until end of line

not_digit:
    mov     r10, 1              ; Any non-digit (letters, signs, spaces) invalidates record
    jmp     next_char           ; Unconditional branch back to loop header

end_of_line:
    call    finish_record       ; Evaluate completed line and update global statistics
    jmp     next_char           ; Resume scanning the next record

; Post-loop boundary check for files lacking a trailing newline on the final line
end_of_data:
    test    r11, r11            ; Was data read since the last LF (or start of file)?
    jz      show_results        ; If 0, file ended cleanly on LF (or was empty); skip
    call    finish_record       ; Finalize the unterminated trailing record

    ; 4. OUTPUT REPORTING & PROCESS TERMINATION
show_results:
    lea     rdi, [msg_total]
    call    print_string
    mov     rax, [total]
    call    print_number
    call    print_nl

    lea     rdi, [msg_valid]
    call    print_string
    mov     rax, [valid]
    call    print_number
    call    print_nl

    lea     rdi, [msg_invalid]
    call    print_string
    mov     rax, [invalid]
    call    print_number
    call    print_nl

    lea     rdi, [msg_sum]
    call    print_string
    mov     rax, [sum]
    call    print_number
    call    print_nl

    ; Print Minimum (outputs "N/A" if zero valid records were found)
    lea     rdi, [msg_min]
    call    print_string
    cmp     qword [valid], 0    ; Check if any valid measurements exist
    je      min_na              ; Branch to "N/A" if valid count == 0
    mov     rax, [min]
    call    print_number
    jmp     min_done
min_na:
    lea     rdi, [msg_na]
    call    print_string
min_done:
    call    print_nl

    ; Print Maximum (outputs "N/A" if zero valid records were found)
    lea     rdi, [msg_max]
    call    print_string
    cmp     qword [valid], 0    ; Check if any valid measurements exist
    je      max_na              ; Branch to "N/A" if valid count == 0
    mov     rax, [max]
    call    print_number
    jmp     max_done
max_na:
    lea     rdi, [msg_na]
    call    print_string
max_done:
    call    print_nl

    ; Invoke sys_exit(0) for clean process termination
    mov     eax, 60             ; rax = 60 (sys_exit)
    xor     edi, edi            ; rdi = 0 (EXIT_SUCCESS)
    syscall

open_error:
    lea     rdi, [err_open]
    call    print_string
    mov     eax, 60             ; rax = 60 (sys_exit)
    mov     edi, 1              ; rdi = 1 (EXIT_FAILURE)
    syscall

read_error:
    lea     rdi, [err_read]
    call    print_string
    mov     rax, 3              ; Clean up open file descriptor before exiting
    mov     rdi, [fd]
    syscall
    mov     eax, 60             ; rax = 60 (sys_exit)
    mov     edi, 1              ; rdi = 1 (EXIT_FAILURE)
    syscall

; 5. STATISTICAL CALCULATION SUBROUTINE
;------------------------------------------------------
; finish_record:
;   Evaluates the current line's validation state, updates global statistics
;   (total, valid, invalid, sum, min, max), and resets per-line registers.
finish_record:
    inc     qword [total]       ; Increment total record counter for every line

    ; Validate record integrity: must have no error flag and at least 1 digit
    test    r10, r10            ; Check invalid character / overflow flag
    jnz     is_invalid          ; Branch if flagged invalid
    test    r9, r9              ; Check digit count (catches blank/whitespace-only lines)
    jz      is_invalid          ; Branch if zero digits were parsed

    ; Update valid measurement statistics
    inc     qword [valid]       ; Increment valid record count
    add     [sum], r8           ; Accumulate current reading into global sum

    ; Update minimum if current reading < [min]
    cmp     r8, [min]           ; Compare current value against stored minimum
    jae     check_max           ; Unsigned >= jump: skip update if not strictly smaller
    mov     [min], r8           ; Store new minimum value

check_max:
    ; Update maximum if current reading > [max]
    cmp     r8, [max]           ; Compare current value against stored maximum
    jbe     reset_line          ; Unsigned <= jump: skip update if not strictly greater
    mov     [max], r8           ; Store new maximum value
    jmp     reset_line

is_invalid:
    inc     qword [invalid]     ; Increment invalid record counter

reset_line:
    ; Clear per-record state registers for the upcoming line
    xor     r8, r8              ; Reset parsed integer accumulator
    xor     r9, r9              ; Reset digit counter
    xor     r10, r10            ; Reset invalid flag
    xor     r11, r11            ; Reset line-started flag
    ret

; ------------------------------------------------------------------------------
; print_string:
;   Calculates length of a null-terminated string at rdi and writes to stdout.
; ------------------------------------------------------------------------------
print_string:
    mov     rsi, rdi            ; rsi = string base address for sys_write
    xor     edx, edx            ; rdx = byte length counter (initialized to 0)
count_len:
    cmp     byte [rsi + rdx], 0 ; Check for null terminator
    je      do_write            ; Exit length loop when '\0' is reached
    inc     rdx                 ; Increment character count
    jmp     count_len
do_write:
    mov     eax, 1              ; rax = 1 (sys_write)
    mov     edi, 1              ; rdi = 1 (stdout file descriptor)
    syscall
    ret

; ------------------------------------------------------------------------------
; print_number:
;   Converts an unsigned 64-bit integer in rax to base-10 ASCII and prints it.
;   Extracts digits least-significant-first via repeated division by 10, filling
;   `numbuf` backwards from right to left.
; ------------------------------------------------------------------------------
print_number:
    lea     rdi, [numbuf + 20]  ; Position write pointer at the end of scratch buffer
    mov     rbx, 10             ; Divisor = 10 for base-10 extraction
digit_loop:
    xor     edx, edx            ; Clear upper 64 bits of dividend (rdx:rax) before div
    div     rbx                 ; Unsigned divide: rax = quotient, rdx = remainder (0-9)
    add     dl, '0'             ; Convert remainder to ASCII character ('0'-'9')
    dec     rdi                 ; Move buffer pointer one byte left
    mov     [rdi], dl           ; Store ASCII digit
    test    rax, rax            ; Are there remaining non-zero digits?
    jnz     digit_loop          ; Loop until quotient reaches 0
    lea     rdx, [numbuf + 20]
    sub     rdx, rdi            ; Calculate exact string length (end_ptr - start_ptr)
    mov     rsi, rdi            ; rsi = pointer to first digit
    mov     eax, 1              ; rax = 1 (sys_write)
    mov     edi, 1              ; rdi = 1 (stdout)
    syscall
    ret

print_nl:
    lea     rdi, [msg_nl]
    jmp     print_string
