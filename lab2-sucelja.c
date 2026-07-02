#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <string.h>
#include <termios.h>
#include <sys/time.h>

#define MAX_PROCESI 20
#define MAX_HISTORY 20

char *history[MAX_HISTORY];
int br_naredbi = 0;
pid_t trenutno_fg_pid = 0;

void kill_proces(int pid, int signal);

void dodaj_history(const char *cmd)
{
	if (br_naredbi < MAX_HISTORY)
	{
		history[br_naredbi++] = strdup(cmd);
	}
}

void ispisi_history()
{
	for (int i = 0; i < br_naredbi; i++)
	{
		printf(" %d %s", i + 1, history[i]);
	}
}

typedef struct
{
	pid_t pid;
	char ime[20];
	int aktivan;
} Proces;

Proces procesi[MAX_PROCESI];
int br_procesa = 0;

void dodaj_proces(pid_t pid, char *ime)
{
	if (br_procesa < MAX_PROCESI)
	{
		procesi[br_procesa].pid = pid;
		strncpy(procesi[br_procesa].ime, ime, sizeof(procesi[br_procesa].ime));
		procesi[br_procesa].aktivan = 1;
		br_procesa++;
	}
	if (pid == trenutno_fg_pid)
	{
		trenutno_fg_pid = 0;
	}
}

void zavrsen(pid_t pid)
{
	for (int i = 0; i < br_procesa; i++)
	{
		if (procesi[i].pid == pid)
		{
			procesi[i].aktivan = 0;
			break;
		}
	}
}
struct sigaction prije;

void obradi_dogadjaj(int sig)
{
	if (sig == SIGINT) // Obrada SIGINT signala
	{
		printf("\n[roditelj] Prekidanjem signala SIGINT šaljemo SIGKILL dijete %d\n", trenutno_fg_pid);
		if (trenutno_fg_pid > 0)
		{
			kill(trenutno_fg_pid, SIGKILL); // Šaljemo SIGKILL djetetu
		}
	}
}

void obradi_signal_zavrsio_neki_proces_dijete(int id)
{
	pid_t pid_zavrsio;
	while ((pid_zavrsio = waitpid(-1, NULL, WNOHANG)) > 0)
	{
		printf("[roditelj %d - SIGCHLD] dijete %d zavrsilo s radom\n", (int)getpid(), pid_zavrsio);
		for (int i = 0; i < br_procesa; i++)
		{
			if (procesi[i].pid == pid_zavrsio)
			{
				procesi[i].aktivan = 0;
				break;
			}
		}

		zavrsen(pid_zavrsio);
		if (pid_zavrsio == trenutno_fg_pid)
		{
			trenutno_fg_pid = 0; // Signaliziraj da je foreground proces završen

			kill(pid_zavrsio, SIGKILL);
		}
	}
}

void kill_proces(int pid, int signal)
{

	if (pid == trenutno_fg_pid)
	{
		printf("[roditelj] Ne možete poslati signal sučelju!\n");
		return;
	}

	if (kill(pid, 0) != 0)
	{

		printf("[roditelj] Proces %d više ne postoji ili ne možete slati signal\n", pid);
		return;
	}

	// Slanje signala procesu
	if (kill(pid, signal) == 0)
	{
		printf("[roditelj] Poslan signal %d procesu %d\n", signal, pid);
		// Čekaj malo aj
		sleep(2);
		pid_t pid_zavrsio;
		for (int i = 0; i < br_procesa; i++)
		{
			if (procesi[i].pid == pid)
			{
				procesi[i].aktivan = 0;
				break;
			}
		}
		while ((pid_zavrsio = waitpid(pid, NULL, WNOHANG)) > 0)
		{

			printf("[roditelj] Proces %d je završen.\n", pid_zavrsio);
			zavrsen(pid_zavrsio);
		}
	}
	else
	{
		printf("[roditelj] Ne mogu poslati signal procesu %d\n", pid);
	}
}

// primjer stvaranja procesa i u njemu pokretanja programa
pid_t pokreni_program(char *naredba[], int u_pozadini)
{
	pid_t pid_novi;
	int argc = 0;

	while (naredba[argc] != NULL)
	{
		argc++;
	}

	if (naredba[0] != NULL && strcmp(naredba[argc - 1], "&") == 0)
	{
		// Ako je zadnji argument '&', uklonimo ga
		naredba[argc - 1] = NULL;
		u_pozadini = 1; // Pokrećemo proces u pozadini
	}
	if ((pid_novi = fork()) == 0)
	{

		printf("[dijete %d] krenuo s radom\n", (int)getpid());
		sigaction(SIGINT, &prije, NULL); // resetiraj signale
		setpgid(pid_novi, pid_novi);	 // stvori novu grupu za ovaj proces
		if (!u_pozadini)
			tcsetpgrp(STDIN_FILENO, getpgid(pid_novi)); // dodijeli terminal

		execvp(naredba[0], naredba);
		perror("Nisam pokrenuo program!");
		sleep(10);
		exit(1);
	}
	else if (pid_novi > 0)
	{
		sleep(5);
		dodaj_proces(pid_novi, naredba[0]);
	}
	else
		perror("fork nije uspio");

	return pid_novi; // roditelj samo dolazi do tuda
}

int main()
{
	struct sigaction act;
	pid_t pid_novi;
	// ostale varijable su definirane neposredno prije koristenja
	// ali SAMO RADI jednostavnijeg praćenja
	// uobicajeno se sve varijable deklariraju ovdje!

	printf("[roditelj %d] krenuo s radom\n", (int)getpid());

	// postavi signale SIGINT i SIGCHLD
	act.sa_handler = obradi_dogadjaj;
	sigemptyset(&act.sa_mask);
	act.sa_flags = 0;
	sigaction(SIGINT, &act, NULL);
	act.sa_handler = obradi_signal_zavrsio_neki_proces_dijete;
	sigaction(SIGCHLD, &act, NULL);
	act.sa_handler = SIG_IGN;
	sigaction(SIGTTOU, &act, NULL); // zbog tcsetpgrp

	struct termios shell_term_settings;
	tcgetattr(STDIN_FILENO, &shell_term_settings);

	// primjer stvaranja procesa i u njemu pokretanja programa
	char *naredba_echo[] = {"echo", "-e", "Jedan\nDva\nTri", NULL};
	pid_novi = pokreni_program(naredba_echo, 0);
	waitpid(pid_novi, NULL, 0); // čekaj da završi

	// uzmi natrag kontrolu nad terminalom
	tcsetpgrp(STDIN_FILENO, getpgid(0));

	size_t vel_buf = 128;
	char buffer[vel_buf];

	do
	{
		// unos teksta i parsiranje
		printf("[roditelj] unesi naredbu: ");

		if (fgets(buffer, vel_buf, stdin) != NULL)
		{
#define MAXARGS 5
			char *argv[MAXARGS];
			int argc = 0;

			if (buffer[0] == '!')
			{
				int n = atoi(&buffer[1]);
				if (n > 0 && n <= br_naredbi)
				{
					printf("[roditelj] ponavljam naredbu broj %d: %s", n, history[n - 1]);
					strncpy(buffer, history[n - 1], vel_buf);
				}
				else
				{
					printf("Greska: nema naredbe broj %d u povijesti.\n", n);
					continue;
				}
			}
			else
			{
				dodaj_history(buffer);
			}

			argv[argc] = strtok(buffer, " \t\n");
			while (argv[argc] != NULL)
			{
				argc++;
				argv[argc] = strtok(NULL, " \t\n");
			}
			if (strcmp(argv[0], "cd") == 0)
			{
				if (argc > 1)
				{
					char *directory = argv[1];
					int ret;

					ret = chdir(directory);
				}
				else
				{
					printf("Nedostaje argument za cd\n");
				}
			}
			else if (strcmp(argv[0], "current") == 0)
			{
				char cwd[1024];
				if (getcwd(cwd, sizeof(cwd)) != NULL)
				{
					printf("Trenutni direktorij: %s\n", cwd);
				}
				else
				{
					perror("getcwd nije uspio");
				}
				continue;
			}

			else if (strcmp(argv[0], "exit") == 0)
			{
				for (int i = 0; i < br_procesa; i++)
				{
					if (procesi[i].aktivan)
					{
						kill(procesi[i].pid, SIGKILL);
					}
				}
				break;
			}
			else if (strcmp(argv[0], "ps") == 0)
			{
				printf("PID\tIme\n");
				for (int i = 0; i < br_procesa; i++)
				{
					if (procesi[i].aktivan)
					{

						printf("%-6d %-20s\n", procesi[i].pid, procesi[i].ime);
					}
				}
				continue;
			}
			else if (strcmp(argv[0], "history") == 0)
			{
				ispisi_history();
				continue;
			}
			else if (strcmp(argv[0], "kill") == 0)
			{
				if (argc == 3)
				{

					printf("Upotreba: kill PID SIGNAL\n");
				}

				pid_t pid = atoi(argv[1]);
				int signal = atoi(argv[2]);

				if (pid <= 0 || signal <= 0)
				{
					printf("Nevažeći PID ili signal.\n");
					continue;
				}

				kill_proces(pid, signal);
			}

			// pokretanje "naredbe" (pretpostavljam da je program)
			else
			{
				printf("[roditelj] pokrecem program\n");
				int u_pozadini = 0;
				if (argc > 0 && strcmp(argv[argc - 1], "&") == 0)
				{
					u_pozadini = 1;
					argv[argc - 1] = NULL;
					argc--;
				}

				pid_novi = pokreni_program(argv, u_pozadini);

				if (!u_pozadini)
				{
					trenutno_fg_pid = pid_novi;
					printf("[roditelj] cekam da zavrsi\n");

					// Čekajte dok dijete ne završi
					pid_t pid_zavrsio;
					while ((pid_zavrsio = waitpid(trenutno_fg_pid, NULL, 0)) <= 0)
					{
						if (pid_zavrsio == -1)
						{
							for (int i = 0; i < br_procesa; i++)
							{
								if (procesi[i].pid == pid_novi)
								{
									procesi[i].aktivan = 0;
									break;
								}
							}
							break;
						}
					}

					tcsetpgrp(STDIN_FILENO, getpgid(0));
					tcsetattr(STDIN_FILENO, 0, &shell_term_settings);
				}
				else
				{

					printf("[roditelj] proces %d pokrenut u pozadini\n", pid_novi);
				}
			}
		}
	} while (strncmp(buffer, "exit", 4) != 0);

	return 0;
}
