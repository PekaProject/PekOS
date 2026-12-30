.func main() -> i
    .regs i, i
    iconst r1, message
    call r2, puts, r1
    iconst r1, 0
    ret r1
.end

.local message
.string message, "Привет, PekOS!"
