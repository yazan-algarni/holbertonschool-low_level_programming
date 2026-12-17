#include <stdio.h>

int main(void)
{
    int choice;

    printf("Simple Calculator\n");
    printf("1) Add\n");
    printf("2) Subtract\n");
    printf("3) Multiply\n");
    printf("4) Divide\n");
    printf("0) Quit\n");
    printf("Choice: ");

    if (scanf("%d", &choice) != 1)
        return 0;

    if (choice == 0)
    {
        printf("Bye!\n");
    }

    return 0;
}

#include <stdio.h>

int main(void)
{
    int choice;

    while (1)
    {
        printf("Simple Calculator\n");
        printf("1) Add\n");
        printf("2) Subtract\n");
        printf("3) Multiply\n");
        printf("4) Divide\n");
        printf("0) Quit\n");
        printf("Choice: ");

        if (scanf("%d", &choice) != 1)
            break;

        if (choice == 0)
        {
            printf("Bye!\n");
            break;
        }

        if (choice < 1 || choice > 4)
        {
            printf("Invalid choice\n");
            continue;
        }

        /* العمليات لم تُنفَّذ بعد */
    }

    return 0;
}

#include <stdio.h>

int main(void)
{
    int choice;
    double a, b;

    while (1)
    {
        printf("Simple Calculator\n");
        printf("1) Add\n");
        printf("2) Subtract\n");
        printf("3) Multiply\n");
        printf("4) Divide\n");
        printf("0) Quit\n");
        printf("Choice: ");

        if (scanf("%d", &choice) != 1)
            break;

        if (choice == 0)
        {
            printf("Bye!\n");
            break;
        }

        if (choice < 1 || choice > 4)
        {
            printf("Invalid choice\n");
            continue;
        }

        if (choice == 1)
        {
            printf("A: ");
            if (scanf("%lf", &a) != 1)
                break;
            printf("B: ");
            if (scanf("%lf", &b) != 1)
                break;

            printf("Result: %g\n", a + b);
        }
    }

    return 0;
}

#include <stdio.h>

int main(void)
{
    int choice;
    double a, b;

    while (1)
    {
        printf("Simple Calculator\n");
        printf("1) Add\n");
        printf("2) Subtract\n");
        printf("3) Multiply\n");
        printf("4) Divide\n");
        printf("0) Quit\n");
        printf("Choice: ");

        if (scanf("%d", &choice) != 1)
            break;

        if (choice == 0)
        {
            printf("Bye!\n");
            break;
        }

        if (choice < 1 || choice > 4)
        {
            printf("Invalid choice\n");
            continue;
        }

        if (choice == 2)
        {
            printf("A: ");
            if (scanf("%lf", &a) != 1)
                break;
            printf("B: ");
            if (scanf("%lf", &b) != 1)
                break;

            printf("Result: %g\n", a - b);
        }
    }

    return 0;
}

#include <stdio.h>

int main(void)
{
    int choice;
    double a, b;

    while (1)
    {
        printf("Simple Calculator\n");
        printf("1) Add\n");
        printf("2) Subtract\n");
        printf("3) Multiply\n");
        printf("4) Divide\n");
        printf("0) Quit\n");
        printf("Choice: ");

        if (scanf("%d", &choice) != 1)
            break;

        if (choice == 0)
        {
            printf("Bye!\n");
            break;
        }

        if (choice < 1 || choice > 4)
        {
            printf("Invalid choice\n");
            continue;
        }

        if (choice == 3)
        {
            printf("A: ");
            if (scanf("%lf", &a) != 1)
                break;
            printf("B: ");
            if (scanf("%lf", &b) != 1)
                break;

            printf("Result: %g\n", a * b);
        }
    }

    return 0;
}

#include <stdio.h>

int main(void)
{
    int choice;
    double a, b;

    while (1)
    {
        printf("Simple Calculator\n");
        printf("1) Add\n");
        printf("2) Subtract\n");
        printf("3) Multiply\n");
        printf("4) Divide\n");
        printf("0) Quit\n");
        printf("Choice: ");

        if (scanf("%d", &choice) != 1)
            break;

        if (choice == 0)
        {
            printf("Bye!\n");
            break;
        }

        if (choice < 1 || choice > 4)
        {
            printf("Invalid choice\n");
            continue;
        }

        if (choice == 4)
        {
            printf("A: ");
            if (scanf("%lf", &a) != 1)
                break;
            printf("B: ");
            if (scanf("%lf", &b) != 1)
                break;

            if (b == 0.0)
                printf("Error: division by zero\n");
            else
                printf("Result: %g\n", a / b);
        }
    }

    return 0;
}

