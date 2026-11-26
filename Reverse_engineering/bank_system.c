#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Global variable to track the account balance */
double balance = 1000.00;

/**
 * struct transaction - Represents a single bank transaction
 * @id: Unique transaction ID
 * @amount: Monetary amount of the transaction
 * @type: Type of transaction ("deposit" or "withdrawal")
 */
struct transaction {
  int id;
  double amount;
  char type[15];
};

/**
 * init_transactions - Populates the array with sample bank transactions
 * @tx: Pointer to the dynamically allocated array of transactions
 * @count: Number of transactions to initialize
 *
 * Return: Nothing (void)
 */
void create_transactions(struct transaction *tx, int count) {
  if (count >= 5) {
    tx[0].id = 101;
    tx[0].amount = 500.00;
    strcpy(tx[0].type, "deposit");

    tx[1].id = 102;
    tx[1].amount = 200.00;
    strcpy(tx[1].type, "withdrawal");

    tx[2].id = 103;
    tx[2].amount = 150.50;
    strcpy(tx[2].type, "deposit");

    tx[3].id = 104;
    tx[3].amount = 75.25;
    strcpy(tx[3].type, "withdrawal");

    tx[4].id = 105;
    tx[4].amount = 300.00;
    strcpy(tx[4].type, "deposit");
  }
}

/**
 * process_transactions - Loops through and processes all transactions
 * @tx: Pointer to the array of transactions
 * @count: Total number of transactions
 * @tot_dep: Pointer to store the sum of all deposits
 * @tot_with: Pointer to store the sum of all withdrawals
 *
 * Return: Nothing (void)
 */
void process_transactions(struct transaction *tx, int count, double *tot_dep,
                          double *tot_with) {

  printf("Here are your most recent transactions:\n");
  int i;

  for (i = 0; i < count; i++) {
    if (strcmp(tx[i].type, "deposit") == 0) {
      *tot_dep += tx[i].amount;
      balance += tx[i].amount;
      printf("ID %d: Deposited $%.2f\n", tx[i].id, tx[i].amount);
    } else if (strcmp(tx[i].type, "withdrawal") == 0) {
      *tot_with += tx[i].amount;
      balance -= tx[i].amount;
      printf("ID %d: Withdrew $%.2f\n", tx[i].id, tx[i].amount);
    } else {
      printf("ID %d: Unknown transaction type\n", tx[i].id);
    }
  }
}

/**
 * print_summary - Displays the final financial totals and balance
 * @tot_dep: Total amount deposited
 * @tot_with: Total amount withdrawn
 *
 * Return: Nothing (void)
 */
void print_summary(double tot_dep, double tot_with) {
  printf("\n--- Account Summary ---\n");
  printf("Total Deposits:    $%.2f\n", tot_dep);
  printf("Total Withdrawals: $%.2f\n", tot_with);
  printf("Final Balance:     $%.2f\n", balance);
}

/**
 * main - Entry point of the bank transaction simulator
 *
 * Return: 0 on success, 1 if memory allocation fails
 */
int main(void) {
  int num_tx = 5;
  double total_deposits = 0.0;
  double total_withdrawals = 0.0;
  struct transaction *tx_list;

  printf("Initial Balance:   $%.2f\n\n", balance);

  /* Dynamically allocate memory for 5 transactions */
  tx_list = malloc(sizeof(struct transaction) * num_tx);
  if (tx_list == NULL) {
    printf("Memory allocation failed.\n");
    return (1);
  }

  /* Run the three user-defined functions */
  create_transactions(tx_list, num_tx);
  process_transactions(tx_list, num_tx, &total_deposits, &total_withdrawals);
  print_summary(total_deposits, total_withdrawals);

  /* Release allocated memory */
  free(tx_list);

  return (0);
}
