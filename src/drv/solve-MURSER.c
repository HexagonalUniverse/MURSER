/** @file       <src/drv/solve-MURSER.c>
 *  @details    MURSER solver driver.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#include <hsched.h>
#include <stdio.h>


/**
 *  Driver.
 */
int main(int argc, const char ** const argsv)
{
	int rc = 0;

	rc = hsched_init();
	if (rc != 0) {
		return - 1;
	}

    const int solve_rc = solve_MURSER(argc, argsv);
	if (solve_rc != 0) {
        fprintf(stderr, "Exited with code %d.\n", solve_rc);
	}

	rc = hsched_exit();
	if (rc != 0) {
		return - 2;
	}


    if (solve_rc != 0) {
        return - 3;
    }
}
