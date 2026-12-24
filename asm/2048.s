# 2048 — pure x86-64 assembly, direct Linux syscalls, no libc, no libraries.
#
# Build:  as --64 -o 2048.o 2048.s && ld -o 2048 2048.o
# Run:    ./2048
# Test:   ./2048 --test   (reads "board:v,v,...(16 values) L|R|U|D" on stdin,
#                           prints resulting 16 values and score; no spawn)
#
# Board model: 16 bytes, one per cell, storing the exponent (0 = empty,
# 1 = 2, 2 = 4, ..., 11 = 2048). Rendering builds one frame in memory and
# emits it with a single write(2) syscall, so there is no flicker.

    .intel_syntax noprefix
    .global _start

# ---- syscall numbers -------------------------------------------------------
    .equ SYS_read,      0
    .equ SYS_write,     1
    .equ SYS_open,      2
    .equ SYS_close,     3
    .equ SYS_ioctl,     16
    .equ SYS_nanosleep, 35
    .equ SYS_exit,      60
    .equ SYS_getrandom, 318

    .equ TCGETS, 0x5401
    .equ TCSETS, 0x5402

# ---- data ------------------------------------------------------------------
    .section .rodata
best_path:      .asciz ".2048-best"
test_flag:      .asciz "--test"

str_clear:      .ascii "\x1b[2J\x1b[H\x1b[?25l"
    .equ len_clear, . - str_clear
str_home:       .ascii "\x1b[H"
    .equ len_home, . - str_home
str_restore:    .ascii "\x1b[0m\x1b[?25h\n"
    .equ len_restore, . - str_restore
str_reset:      .ascii "\x1b[0m"
    .equ len_reset, . - str_reset
str_crlf:       .ascii "\r\n"
    .equ len_crlf, . - str_crlf

# Tile background colors (RGB) indexed by exponent 0..15, original 2048 palette
# adapted to a dark board. Exponent 0 is the empty cell.
tile_rgb:
    .byte 42, 42, 62        # empty
    .byte 238, 228, 218     # 2
    .byte 237, 224, 200     # 4
    .byte 242, 177, 121     # 8
    .byte 245, 149, 99      # 16
    .byte 246, 124, 95      # 32
    .byte 246, 94, 59       # 64
    .byte 237, 207, 114     # 128
    .byte 237, 204, 97      # 256
    .byte 237, 200, 80      # 512
    .byte 237, 197, 63      # 1024
    .byte 237, 194, 46      # 2048
    .byte 60, 58, 50        # 4096+
    .byte 60, 58, 50
    .byte 60, 58, 50
    .byte 60, 58, 50

title_art:
    .ascii "\x1b[38;2;237;194;46m\x1b[1m"
    .ascii "   ██████╗  ██████╗ ██╗  ██╗ █████╗ \r\n"
    .ascii "   ╚════██╗██╔═████╗██║  ██║██╔══██╗\r\n"
    .ascii "    █████╔╝██║██╔██║███████║╚█████╔╝\r\n"
    .ascii "   ██╔═══╝ ████╔╝██║╚════██║██╔══██╗\r\n"
    .ascii "   ███████╗╚██████╔╝     ██║╚█████╔╝\r\n"
    .ascii "   ╚══════╝ ╚═════╝      ╚═╝ ╚════╝ \x1b[0m\r\n"
    .equ len_title, . - title_art

str_score:      .ascii "\x1b[38;2;187;173;160m  SCORE \x1b[1m\x1b[38;2;249;246;242m"
    .equ len_score, . - str_score
str_best:       .ascii "\x1b[0m\x1b[38;2;187;173;160m   BEST \x1b[1m\x1b[38;2;249;246;242m"
    .equ len_best, . - str_best
str_moves:      .ascii "\x1b[0m\x1b[38;2;187;173;160m   MOVES \x1b[1m\x1b[38;2;249;246;242m"
    .equ len_moves, . - str_moves
str_footer:     .ascii "\x1b[0m\x1b[38;2;143;122;102m  ←↑↓→ / WASD move    R restart    Q quit\x1b[0m\r\n"
    .equ len_footer, . - str_footer
str_win:        .ascii "\x1b[1m\x1b[38;2;237;194;46m  ★ 2048! You win — press C to keep going, Q to quit ★\x1b[0m\r\n"
    .equ len_win, . - str_win
str_lose:       .ascii "\x1b[1m\x1b[38;2;246;94;59m  Game over — press R to restart, Q to quit\x1b[0m\r\n"
    .equ len_lose, . - str_lose
str_blank:      .ascii "\x1b[0m                                        \r\n"
    .equ len_blank, . - str_blank

# Line index tables: for each direction, 4 lines x 4 cell indices in the
# order tiles travel (first cell = destination edge).
# dir: 0=left 1=right 2=up 3=down
line_tables:
    .byte 0,1,2,3,   4,5,6,7,   8,9,10,11,  12,13,14,15      # left
    .byte 3,2,1,0,   7,6,5,4,   11,10,9,8,  15,14,13,12      # right
    .byte 0,4,8,12,  1,5,9,13,  2,6,10,14,  3,7,11,15       # up
    .byte 12,8,4,0,  13,9,5,1,  14,10,6,2,  15,11,7,3       # down

    .section .bss
board:          .skip 16
old_board:      .skip 16
line_in:        .skip 4
line_out:       .skip 4
score:          .skip 8
best:           .skip 8
moves:          .skip 8
state:          .skip 8          # 0 playing, 1 won (waiting), 2 lost, 3 won-continued
spawn_idx:      .skip 8
merged_mask:    .skip 8          # bitmask of cells created by a merge (for pop anim)
anim_step:      .skip 8          # 0..3 brightness ramp for spawn/merge pop
termios_old:    .skip 64
termios_raw:    .skip 64
inbuf:          .skip 64
randbuf:        .skip 16
framebuf:       .skip 65536
out_ptr:        .skip 8
numbuf:         .skip 32
filebuf:        .skip 32
testbuf:        .skip 4096

    .section .text

# ============================================================================
# Entry
# ============================================================================
_start:
    mov     rax, [rsp]              # argc
    cmp     rax, 2
    jl      .Lgame
    mov     rsi, [rsp + 16]         # argv[1]
    lea     rdi, [rip + test_flag]
    call    streq
    test    rax, rax
    jnz     test_mode
.Lgame:
    call    load_best
    call    term_raw
    lea     rsi, [rip + str_clear]
    mov     rdx, len_clear
    call    write_stdout
    call    new_game
.Lloop:
    call    render
    # read input (blocking, VMIN=1)
    xor     eax, eax                # SYS_read
    xor     edi, edi                # stdin
    lea     rsi, [rip + inbuf]
    mov     rdx, 64
    syscall
    test    rax, rax
    jle     .Lquit
    mov     rbx, rax                # bytes read
    lea     rsi, [rip + inbuf]
    movzx   eax, byte ptr [rsi]
    cmp     al, 3                   # Ctrl-C (ISIG off in raw mode)
    je      .Lquit
    cmp     al, 'q'
    je      .Lquit
    cmp     al, 'Q'
    je      .Lquit
    cmp     al, 27                  # ESC: arrow sequence or bare Esc = quit
    je      .Lescape
    cmp     al, 'r'
    je      .Lrestart
    cmp     al, 'R'
    je      .Lrestart
    cmp     al, 'c'
    je      .Lcontinue
    cmp     al, 'C'
    je      .Lcontinue
    # WASD
    cmp     al, 'a'
    je      .Lmove_left
    cmp     al, 'A'
    je      .Lmove_left
    cmp     al, 'd'
    je      .Lmove_right
    cmp     al, 'D'
    je      .Lmove_right
    cmp     al, 'w'
    je      .Lmove_up
    cmp     al, 'W'
    je      .Lmove_up
    cmp     al, 's'
    je      .Lmove_down
    cmp     al, 'S'
    je      .Lmove_down
    jmp     .Lloop

.Lescape:
    cmp     rbx, 3
    jl      .Lquit                  # bare Esc
    cmp     byte ptr [rsi + 1], '['
    jne     .Lloop
    movzx   eax, byte ptr [rsi + 2]
    cmp     al, 'D'
    je      .Lmove_left
    cmp     al, 'C'
    je      .Lmove_right
    cmp     al, 'A'
    je      .Lmove_up
    cmp     al, 'B'
    je      .Lmove_down
    jmp     .Lloop

.Lrestart:
    call    new_game
    jmp     .Lloop
.Lcontinue:
    cmp     qword ptr [rip + state], 1
    jne     .Lloop
    mov     qword ptr [rip + state], 3
    jmp     .Lloop

.Lmove_left:
    xor     edi, edi
    jmp     .Ldo_move
.Lmove_right:
    mov     edi, 1
    jmp     .Ldo_move
.Lmove_up:
    mov     edi, 2
    jmp     .Ldo_move
.Lmove_down:
    mov     edi, 3
.Ldo_move:
    cmp     qword ptr [rip + state], 2
    je      .Lloop                  # lost: only R/Q
    cmp     qword ptr [rip + state], 1
    je      .Lloop                  # won: wait for C/Q
    call    apply_move              # edi = direction, returns rax=changed
    test    rax, rax
    jz      .Lloop
    inc     qword ptr [rip + moves]
    call    spawn_tile
    call    update_best
    call    check_end
    call    animate_pop
    jmp     .Lloop

.Lquit:
    call    save_best
    lea     rsi, [rip + str_restore]
    mov     rdx, len_restore
    call    write_stdout
    call    term_restore
    xor     edi, edi
    mov     eax, SYS_exit
    syscall

# ============================================================================
# Game state
# ============================================================================
new_game:
    lea     rdi, [rip + board]
    xor     eax, eax
    mov     ecx, 16
    rep     stosb
    mov     qword ptr [rip + score], 0
    mov     qword ptr [rip + moves], 0
    mov     qword ptr [rip + state], 0
    mov     qword ptr [rip + merged_mask], 0
    call    spawn_tile
    call    spawn_tile
    ret

# spawn_tile: place 2 (90%) or 4 (10%) on a random empty cell.
spawn_tile:
    push    rbx
    push    r12
    # count empties
    lea     rsi, [rip + board]
    xor     ebx, ebx                # empty count
    xor     ecx, ecx
.Lcount:
    cmp     byte ptr [rsi + rcx], 0
    jne     .Lcount_next
    inc     ebx
.Lcount_next:
    inc     ecx
    cmp     ecx, 16
    jl      .Lcount
    test    ebx, ebx
    jz      .Lspawn_done
    call    rand64                  # rax = random
    xor     edx, edx
    div     rbx                     # rdx = index among empties
    mov     r12, rdx
    call    rand64
    # value: rax % 10 == 0 -> exponent 2 (tile 4), else exponent 1 (tile 2)
    xor     edx, edx
    mov     ecx, 10
    div     rcx
    mov     al, 1
    test    rdx, rdx
    jnz     .Lhave_val
    mov     al, 2
.Lhave_val:
    lea     rsi, [rip + board]
    xor     ecx, ecx
.Lfind:
    cmp     byte ptr [rsi + rcx], 0
    jne     .Lfind_next
    test    r12, r12
    jz      .Lplace
    dec     r12
.Lfind_next:
    inc     ecx
    jmp     .Lfind
.Lplace:
    mov     [rsi + rcx], al
    mov     [rip + spawn_idx], rcx
.Lspawn_done:
    pop     r12
    pop     rbx
    ret

# rand64: getrandom syscall, clock fallback via rdtsc.
rand64:
    mov     eax, SYS_getrandom
    lea     rdi, [rip + randbuf]
    mov     rsi, 8
    xor     edx, edx
    syscall
    cmp     rax, 8
    jne     .Lrand_fallback
    mov     rax, [rip + randbuf]
    ret
.Lrand_fallback:
    rdtsc
    shl     rdx, 32
    or      rax, rdx
    # xorshift scramble
    mov     rcx, rax
    shl     rcx, 13
    xor     rax, rcx
    mov     rcx, rax
    shr     rcx, 7
    xor     rax, rcx
    ret

# apply_move(edi=dir) -> rax = 1 if board changed.
# For each of 4 lines: gather, compact, merge equal neighbours once, write back.
apply_move:
    push    rbx
    push    r12
    push    r13
    push    r14
    push    r15
    mov     r12d, edi               # direction
    # snapshot old board
    lea     rsi, [rip + board]
    lea     rdi, [rip + old_board]
    mov     ecx, 16
    rep     movsb
    mov     qword ptr [rip + merged_mask], 0
    xor     r13d, r13d              # line number
.Lline:
    # gather line_in[0..3]
    lea     rax, [rip + line_tables]
    mov     ecx, r12d
    shl     ecx, 4                  # dir * 16
    mov     edx, r13d
    shl     edx, 2                  # line * 4
    add     ecx, edx
    add     rax, rcx                # table pointer for this line
    lea     rsi, [rip + board]
    lea     rdi, [rip + line_in]
    xor     ecx, ecx
.Lgather:
    movzx   edx, byte ptr [rax + rcx]
    movzx   edx, byte ptr [rsi + rdx]
    mov     [rdi + rcx], dl
    inc     ecx
    cmp     ecx, 4
    jl      .Lgather
    # compact non-zero into line_out, then merge pass
    lea     rsi, [rip + line_in]
    lea     rdi, [rip + line_out]
    mov     dword ptr [rdi], 0
    xor     ecx, ecx                # read index
    xor     edx, edx                # write index
.Lcompact:
    cmp     ecx, 4
    jge     .Lmerge_init
    movzx   eax, byte ptr [rsi + rcx]
    test    al, al
    jz      .Lcompact_next
    mov     [rdi + rdx], al
    inc     edx
.Lcompact_next:
    inc     ecx
    jmp     .Lcompact
.Lmerge_init:
    xor     ecx, ecx                # i
.Lmerge:
    cmp     ecx, 3
    jge     .Lscatter
    movzx   eax, byte ptr [rdi + rcx]
    test    al, al
    jz      .Lmerge_next
    cmp     al, [rdi + rcx + 1]
    jne     .Lmerge_next
    # merge: exponent++, score += 2^new_exp, shift tail left
    inc     al
    mov     [rdi + rcx], al
    push    rcx
    mov     ecx, eax
    mov     eax, 1
    shl     eax, cl                 # tile value
    add     [rip + score], rax
    pop     rcx
    # mark merged cell in mask (destination index resolved at scatter)
    mov     byte ptr [rdi + rcx + 1], 0
    # shift remaining left by one
    lea     r8, [rcx + 1]
.Lshift:
    cmp     r8, 3
    jge     .Lshift_done
    movzx   eax, byte ptr [rdi + r8 + 1]
    mov     [rdi + r8], al
    inc     r8
    jmp     .Lshift
.Lshift_done:
    mov     byte ptr [rdi + 3], 0
    # record merge position: line r13, slot rcx -> set bit later via r14 list
    mov     rax, r13
    shl     rax, 2
    add     rax, rcx                # slot id 0..15 in line space
    mov     r14, 1
    push    rcx
    mov     rcx, rax
    shl     r14, cl
    or      [rip + merged_mask], r14
    pop     rcx
.Lmerge_next:
    inc     ecx
    jmp     .Lmerge
.Lscatter:
    lea     rax, [rip + line_tables]
    mov     ecx, r12d
    shl     ecx, 4
    mov     edx, r13d
    shl     edx, 2
    add     ecx, edx
    add     rax, rcx
    lea     rsi, [rip + board]
    lea     rdi, [rip + line_out]
    xor     ecx, ecx
.Lscatter_loop:
    movzx   edx, byte ptr [rax + rcx]
    movzx   r8d, byte ptr [rdi + rcx]
    mov     [rsi + rdx], r8b
    inc     ecx
    cmp     ecx, 4
    jl      .Lscatter_loop
    inc     r13d
    cmp     r13d, 4
    jl      .Lline
    # translate merged_mask from line space to board indices
    mov     r14, [rip + merged_mask]
    mov     qword ptr [rip + merged_mask], 0
    xor     ecx, ecx
.Lmask_loop:
    cmp     ecx, 16
    jge     .Lchanged
    bt      r14, rcx
    jnc     .Lmask_next
    lea     rax, [rip + line_tables]
    mov     edx, r12d
    shl     edx, 4
    add     rax, rdx
    movzx   edx, byte ptr [rax + rcx]
    mov     r8, 1
    push    rcx
    mov     ecx, edx
    shl     r8, cl
    or      [rip + merged_mask], r8
    pop     rcx
.Lmask_next:
    inc     ecx
    jmp     .Lmask_loop
.Lchanged:
    lea     rsi, [rip + board]
    lea     rdi, [rip + old_board]
    xor     ecx, ecx
    xor     eax, eax
.Lcmp_loop:
    movzx   edx, byte ptr [rsi + rcx]
    cmp     dl, [rdi + rcx]
    je      .Lcmp_next
    mov     eax, 1
.Lcmp_next:
    inc     ecx
    cmp     ecx, 16
    jl      .Lcmp_loop
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbx
    ret

# check_end: set state on win (first 2048) or loss (no empty, no equal neighbours)
check_end:
    lea     rsi, [rip + board]
    cmp     qword ptr [rip + state], 0
    jne     .Lcheck_lose
    xor     ecx, ecx
.Lwin_scan:
    cmp     byte ptr [rsi + rcx], 11
    je      .Lwon
    inc     ecx
    cmp     ecx, 16
    jl      .Lwin_scan
    jmp     .Lcheck_lose
.Lwon:
    mov     qword ptr [rip + state], 1
    ret
.Lcheck_lose:
    xor     ecx, ecx
.Lempty_scan:
    cmp     byte ptr [rsi + rcx], 0
    je      .Lalive
    inc     ecx
    cmp     ecx, 16
    jl      .Lempty_scan
    # full board: any equal horizontal/vertical neighbours?
    xor     ecx, ecx
.Ladj:
    mov     eax, ecx
    and     eax, 3
    cmp     eax, 3
    je      .Ladj_vert
    movzx   eax, byte ptr [rsi + rcx]
    cmp     al, [rsi + rcx + 1]
    je      .Lalive
.Ladj_vert:
    cmp     ecx, 12
    jge     .Ladj_next
    movzx   eax, byte ptr [rsi + rcx]
    cmp     al, [rsi + rcx + 4]
    je      .Lalive
.Ladj_next:
    inc     ecx
    cmp     ecx, 16
    jl      .Ladj
    mov     qword ptr [rip + state], 2
.Lalive:
    ret

update_best:
    mov     rax, [rip + score]
    cmp     rax, [rip + best]
    jle     .Lub_done
    mov     [rip + best], rax
.Lub_done:
    ret

# animate_pop: 4 quick frames ramping brightness of spawned/merged cells.
animate_pop:
    push    rbx
    xor     ebx, ebx
.Lanim:
    mov     [rip + anim_step], rbx
    call    render
    # nanosleep 28ms
    lea     rdi, [rip + ts_sleep]
    xor     esi, esi
    mov     eax, SYS_nanosleep
    syscall
    inc     rbx
    cmp     rbx, 4
    jl      .Lanim
    mov     qword ptr [rip + anim_step], 4   # full brightness marker
    pop     rbx
    ret
    .section .rodata
ts_sleep:       .quad 0, 28000000
    .section .text

# ============================================================================
# Rendering — build the whole frame in framebuf, one write syscall.
# ============================================================================
render:
    push    rbx
    push    r12
    push    r13
    lea     rax, [rip + framebuf]
    mov     [rip + out_ptr], rax
    lea     rsi, [rip + str_home]
    mov     rdx, len_home
    call    append_bytes
    lea     rsi, [rip + title_art]
    mov     rdx, len_title
    call    append_bytes
    # score line
    lea     rsi, [rip + str_score]
    mov     rdx, len_score
    call    append_bytes
    mov     rax, [rip + score]
    call    append_num
    lea     rsi, [rip + str_best]
    mov     rdx, len_best
    call    append_bytes
    mov     rax, [rip + best]
    call    append_num
    lea     rsi, [rip + str_moves]
    mov     rdx, len_moves
    call    append_bytes
    mov     rax, [rip + moves]
    call    append_num
    lea     rsi, [rip + str_reset]
    mov     rdx, len_reset
    call    append_bytes
    lea     rsi, [rip + str_crlf]
    mov     rdx, len_crlf
    call    append_bytes
    lea     rsi, [rip + str_crlf]
    mov     rdx, len_crlf
    call    append_bytes
    # board: 4 rows of tiles, each tile 8 wide x 3 tall, 1-space gutter
    xor     r12d, r12d              # board row
.Lrow:
    xor     r13d, r13d              # sub-row 0..2
.Lsubrow:
    mov     al, ' '
    call    append_char
    call    append_char
    xor     ebx, ebx                # board col
.Lcol:
    mov     eax, r12d
    shl     eax, 2
    add     eax, ebx                # cell index
    call    render_cell             # eax=idx, r13d=subrow
    mov     al, ' '
    push    rax
    lea     rsi, [rip + str_reset]
    mov     rdx, len_reset
    call    append_bytes
    pop     rax
    call    append_char
    inc     ebx
    cmp     ebx, 4
    jl      .Lcol
    lea     rsi, [rip + str_crlf]
    mov     rdx, len_crlf
    call    append_bytes
    inc     r13d
    cmp     r13d, 3
    jl      .Lsubrow
    # gutter line between tile rows
    lea     rsi, [rip + str_blank]
    mov     rdx, len_blank
    call    append_bytes
    inc     r12d
    cmp     r12d, 4
    jl      .Lrow
    # status / footer
    cmp     qword ptr [rip + state], 1
    je      .Lshow_win
    cmp     qword ptr [rip + state], 2
    je      .Lshow_lose
    lea     rsi, [rip + str_blank]
    mov     rdx, len_blank
    call    append_bytes
    jmp     .Lfooter
.Lshow_win:
    lea     rsi, [rip + str_win]
    mov     rdx, len_win
    call    append_bytes
    jmp     .Lfooter
.Lshow_lose:
    lea     rsi, [rip + str_lose]
    mov     rdx, len_lose
    call    append_bytes
.Lfooter:
    lea     rsi, [rip + str_footer]
    mov     rdx, len_footer
    call    append_bytes
    # flush: single write
    lea     rsi, [rip + framebuf]
    mov     rdx, [rip + out_ptr]
    sub     rdx, rsi
    call    write_stdout
    pop     r13
    pop     r12
    pop     rbx
    ret

# render_cell(eax=cell index, r13d=subrow): appends 8-char wide tile slice.
render_cell:
    push    rbx
    push    r12
    push    r14
    push    r15
    mov     r14d, eax               # index
    lea     rsi, [rip + board]
    movzx   r15d, byte ptr [rsi + rax]   # exponent
    # background color, with pop brightness for spawn/merged during anim
    lea     rax, [rip + tile_rgb]
    mov     ecx, r15d
    lea     rcx, [rcx + rcx*2]      # exp*3
    add     rax, rcx
    movzx   ebx, byte ptr [rax]     # R
    movzx   r12d, byte ptr [rax + 1] # G
    movzx   eax, byte ptr [rax + 2] # B
    push    rax
    # brightness factor: if animating and cell is spawn/merged, scale 40%..100%
    mov     rax, [rip + anim_step]
    cmp     rax, 4
    jge     .Lfull_bright
    cmp     r14, [rip + spawn_idx]
    je      .Ldim
    mov     rax, [rip + merged_mask]
    bt      rax, r14
    jnc     .Lfull_bright
.Ldim:
    # factor = 100 + anim_step*50  (out of 250) -> 40%,60%,80%,100%
    mov     rax, [rip + anim_step]
    imul    rax, rax, 50
    add     rax, 100                # rax = factor
    push    rax
    imul    rbx, rax
    shr     rbx, 8
    imul    r12, rax
    shr     r12, 8
    pop     rax
    mov     rcx, [rsp]              # B
    imul    rcx, rax
    shr     rcx, 8
    mov     [rsp], rcx
.Lfull_bright:
    # ESC[48;2;R;G;Bm
    lea     rsi, [rip + esc_bg]
    mov     rdx, 7
    call    append_bytes
    mov     rax, rbx
    call    append_num
    mov     al, ';'
    call    append_char
    mov     rax, r12
    call    append_num
    mov     al, ';'
    call    append_char
    pop     rax                     # B
    call    append_num
    mov     al, 'm'
    call    append_char
    # foreground: dark text on light tiles (exp 1,2), white otherwise
    cmp     r15d, 2
    jbe     .Lfg_dark
    lea     rsi, [rip + esc_fg_light]
    mov     rdx, 23
    call    append_bytes
    jmp     .Lcell_text
.Lfg_dark:
    lea     rsi, [rip + esc_fg_dark]
    mov     rdx, 23
    call    append_bytes
.Lcell_text:
    cmp     r13d, 1
    jne     .Lcell_blank
    test    r15d, r15d
    jz      .Lcell_blank
    # number = 1 << exp, centered in 8
    mov     eax, 1
    mov     ecx, r15d
    shl     eax, cl
    push    rax
    call    num_digits              # rax=value -> rax=digits (value preserved on stack)
    mov     rcx, 8
    sub     rcx, rax
    shr     rcx, 1                  # left pad
    mov     rbx, rcx
.Lpad_left:
    test    rbx, rbx
    jz      .Lnum_out
    mov     al, ' '
    call    append_char
    dec     rbx
    jmp     .Lpad_left
.Lnum_out:
    pop     rax
    push    rax
    call    append_num
    pop     rax
    call    num_digits
    mov     rcx, 8
    sub     rcx, rax
    mov     rax, rcx
    shr     rax, 1
    sub     rcx, rax                # right pad = ceil
    mov     rbx, rcx
.Lpad_right:
    test    rbx, rbx
    jz      .Lcell_done
    mov     al, ' '
    call    append_char
    dec     rbx
    jmp     .Lpad_right
.Lcell_blank:
    mov     ebx, 8
.Lblank_loop:
    mov     al, ' '
    call    append_char
    dec     ebx
    jnz     .Lblank_loop
.Lcell_done:
    pop     r15
    pop     r14
    pop     r12
    pop     rbx
    ret

    .section .rodata
esc_bg:         .ascii "\x1b[48;2;"
esc_fg_dark:    .ascii "\x1b[1m\x1b[38;2;119;110;101m"
    .equ len_fg_dark, . - esc_fg_dark
esc_fg_light:   .ascii "\x1b[1m\x1b[38;2;249;246;242m"
    .equ len_fg_light, . - esc_fg_light
    .section .text

# num_digits(rax) -> rax = decimal digit count (min 1)
num_digits:
    push    rbx
    push    rcx
    push    rdx
    mov     ebx, 1
    mov     ecx, 10
.Lnd:
    cmp     rax, 10
    jl      .Lnd_done
    xor     edx, edx
    div     rcx
    inc     ebx
    jmp     .Lnd
.Lnd_done:
    mov     eax, ebx
    pop     rdx
    pop     rcx
    pop     rbx
    ret

# ---- frame buffer append helpers -------------------------------------------
append_bytes:                       # rsi=src rdx=len
    push    rcx
    push    rdi
    mov     rdi, [rip + out_ptr]
    mov     rcx, rdx
    rep     movsb
    mov     [rip + out_ptr], rdi
    pop     rdi
    pop     rcx
    ret

append_char:                        # al = char
    push    rdi
    mov     rdi, [rip + out_ptr]
    mov     [rdi], al
    inc     rdi
    mov     [rip + out_ptr], rdi
    pop     rdi
    ret

append_num:                         # rax = unsigned value
    push    rbx
    push    rcx
    push    rdx
    push    rsi
    lea     rsi, [rip + numbuf + 32]
    mov     ecx, 10
    test    rax, rax
    jnz     .Lan_loop
    dec     rsi
    mov     byte ptr [rsi], '0'
    jmp     .Lan_out
.Lan_loop:
    test    rax, rax
    jz      .Lan_out
    xor     edx, edx
    div     rcx
    add     dl, '0'
    dec     rsi
    mov     [rsi], dl
    jmp     .Lan_loop
.Lan_out:
    lea     rdx, [rip + numbuf + 32]
    sub     rdx, rsi
    call    append_bytes
    pop     rsi
    pop     rdx
    pop     rcx
    pop     rbx
    ret

write_stdout:                       # rsi=buf rdx=len
    mov     eax, SYS_write
    mov     edi, 1
    syscall
    ret

streq:                              # rdi, rsi -> rax=1 if equal
.Lstreq:
    movzx   eax, byte ptr [rdi]
    movzx   ecx, byte ptr [rsi]
    cmp     al, cl
    jne     .Lstreq_no
    test    al, al
    jz      .Lstreq_yes
    inc     rdi
    inc     rsi
    jmp     .Lstreq
.Lstreq_yes:
    mov     eax, 1
    ret
.Lstreq_no:
    xor     eax, eax
    ret

# ============================================================================
# Terminal raw mode
# ============================================================================
term_raw:
    mov     eax, SYS_ioctl
    xor     edi, edi
    mov     esi, TCGETS
    lea     rdx, [rip + termios_old]
    syscall
    # copy old -> raw
    lea     rsi, [rip + termios_old]
    lea     rdi, [rip + termios_raw]
    mov     ecx, 64
    rep     movsb
    lea     rdi, [rip + termios_raw]
    # c_iflag: clear BRKINT(0x2) ICRNL(0x100) INPCK(0x10) ISTRIP(0x20) IXON(0x400)
    and     dword ptr [rdi], ~0x532
    # c_oflag: clear OPOST(0x1)
    and     dword ptr [rdi + 4], ~1
    # c_cflag: set CS8(0x30)
    or      dword ptr [rdi + 8], 0x30
    # c_lflag: clear ECHO(0x8) ICANON(0x2) IEXTEN(0x8000) ISIG(0x1)
    and     dword ptr [rdi + 12], ~0x800B
    # c_cc: VMIN(6)=1 at offset 17+6, VTIME(5)=0 at 17+5
    mov     byte ptr [rdi + 22], 0
    mov     byte ptr [rdi + 23], 1
    mov     eax, SYS_ioctl
    xor     edi, edi
    mov     esi, TCSETS
    lea     rdx, [rip + termios_raw]
    syscall
    ret

term_restore:
    mov     eax, SYS_ioctl
    xor     edi, edi
    mov     esi, TCSETS
    lea     rdx, [rip + termios_old]
    syscall
    ret

# ============================================================================
# Best score persistence (.2048-best in cwd, plain decimal)
# ============================================================================
load_best:
    mov     eax, SYS_open
    lea     rdi, [rip + best_path]
    xor     esi, esi                # O_RDONLY
    xor     edx, edx
    syscall
    test    rax, rax
    js      .Llb_done
    mov     rdi, rax
    push    rdi
    mov     eax, SYS_read
    lea     rsi, [rip + filebuf]
    mov     rdx, 31
    syscall
    pop     rdi
    push    rax
    mov     eax, SYS_close
    syscall
    pop     rcx
    test    rcx, rcx
    jle     .Llb_done
    lea     rsi, [rip + filebuf]
    xor     eax, eax
.Llb_parse:
    test    rcx, rcx
    jz      .Llb_store
    movzx   edx, byte ptr [rsi]
    cmp     dl, '0'
    jl      .Llb_store
    cmp     dl, '9'
    jg      .Llb_store
    imul    rax, rax, 10
    sub     edx, '0'
    add     rax, rdx
    inc     rsi
    dec     rcx
    jmp     .Llb_parse
.Llb_store:
    mov     [rip + best], rax
.Llb_done:
    ret

save_best:
    push    rbx
    mov     eax, SYS_open
    lea     rdi, [rip + best_path]
    mov     esi, 0x241              # O_WRONLY|O_CREAT|O_TRUNC
    mov     edx, 0x1A4              # 0644
    syscall
    test    rax, rax
    js      .Lsb_done
    mov     rbx, rax
    # format best into numbuf via append machinery on framebuf scratch
    lea     rax, [rip + framebuf]
    mov     [rip + out_ptr], rax
    mov     rax, [rip + best]
    call    append_num
    mov     al, 10
    call    append_char
    mov     eax, SYS_write
    mov     rdi, rbx
    lea     rsi, [rip + framebuf]
    mov     rdx, [rip + out_ptr]
    sub     rdx, rsi
    syscall
    mov     eax, SYS_close
    mov     rdi, rbx
    syscall
.Lsb_done:
    pop     rbx
    ret

# ============================================================================
# --test mode: stdin "board:v,...(16) L|R|U|D" -> stdout board + score
# Pure move, no spawn. Score = points gained by this move.
# ============================================================================
test_mode:
    xor     eax, eax
    xor     edi, edi
    lea     rsi, [rip + testbuf]
    mov     rdx, 4095
    syscall
    test    rax, rax
    jle     .Lt_exit
    lea     rsi, [rip + testbuf]
    mov     byte ptr [rsi + rax], 0
    # parse 16 integers (tile values) -> exponents
    lea     rdi, [rip + board]
    xor     ebx, ebx                # cells parsed
.Lt_parse:
    cmp     ebx, 16
    jge     .Lt_move_char
    # skip non-digits
.Lt_skip:
    movzx   eax, byte ptr [rsi]
    test    al, al
    jz      .Lt_move_char
    cmp     al, '0'
    jl      .Lt_skip_next
    cmp     al, '9'
    jle     .Lt_num
.Lt_skip_next:
    inc     rsi
    jmp     .Lt_skip
.Lt_num:
    xor     eax, eax
.Lt_digits:
    movzx   ecx, byte ptr [rsi]
    cmp     cl, '0'
    jl      .Lt_num_done
    cmp     cl, '9'
    jg      .Lt_num_done
    imul    rax, rax, 10
    sub     ecx, '0'
    add     rax, rcx
    inc     rsi
    jmp     .Lt_digits
.Lt_num_done:
    # value -> exponent
    xor     ecx, ecx
    test    rax, rax
    jz      .Lt_store
.Lt_log:
    shr     rax, 1
    inc     ecx
    cmp     rax, 1
    jg      .Lt_log
.Lt_store:
    mov     [rdi + rbx], cl
    inc     ebx
    jmp     .Lt_parse
.Lt_move_char:
    # find move letter
.Lt_find:
    movzx   eax, byte ptr [rsi]
    test    al, al
    jz      .Lt_print
    cmp     al, 'L'
    je      .Lt_left
    cmp     al, 'R'
    je      .Lt_right
    cmp     al, 'U'
    je      .Lt_up
    cmp     al, 'D'
    je      .Lt_down
    inc     rsi
    jmp     .Lt_find
.Lt_left:
    xor     edi, edi
    jmp     .Lt_apply
.Lt_right:
    mov     edi, 1
    jmp     .Lt_apply
.Lt_up:
    mov     edi, 2
    jmp     .Lt_apply
.Lt_down:
    mov     edi, 3
.Lt_apply:
    mov     qword ptr [rip + score], 0
    call    apply_move
.Lt_print:
    lea     rax, [rip + framebuf]
    mov     [rip + out_ptr], rax
    lea     rsi, [rip + str_board_out]
    mov     rdx, 6
    call    append_bytes
    xor     ebx, ebx
.Lt_out_loop:
    lea     rsi, [rip + board]
    movzx   ecx, byte ptr [rsi + rbx]
    test    ecx, ecx
    jz      .Lt_zero
    mov     eax, 1
    shl     eax, cl
    jmp     .Lt_out_num
.Lt_zero:
    xor     eax, eax
.Lt_out_num:
    call    append_num
    cmp     ebx, 15
    jge     .Lt_out_score
    mov     al, ','
    call    append_char
    inc     ebx
    jmp     .Lt_out_loop
.Lt_out_score:
    mov     al, 10
    call    append_char
    lea     rsi, [rip + str_score_out]
    mov     rdx, 6
    call    append_bytes
    mov     rax, [rip + score]
    call    append_num
    mov     al, 10
    call    append_char
    lea     rsi, [rip + framebuf]
    mov     rdx, [rip + out_ptr]
    sub     rdx, rsi
    call    write_stdout
.Lt_exit:
    xor     edi, edi
    mov     eax, SYS_exit
    syscall

    .section .rodata
str_board_out:  .ascii "board:"
str_score_out:  .ascii "score:"
    .section .note.GNU-stack,"",@progbits
