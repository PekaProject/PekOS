/* Expect a diagnostic for an unknown external call. */
extern int missing(int x);
int main(void) {
    return missing(7);
}
