#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>


#define MAX_COMMAND_LEN 1024
#define MAX_ARGS 64


// Découpe la ligne de commande en tokens et remplit le tableau argv
void decouper_commande(char *commande, char *argv[]) {
    int i = 0;
    char *token = strtok(commande, " "); 
    while (token != NULL && i < MAX_ARGS - 1) {
        argv[i++] = token;
        token = strtok(NULL, " ");
    }
    argv[i] = NULL;
}


// gérer les redirections < et >
void gerer_redirections(char *argv[]) {
    for (int j = 0; argv[j] != NULL; j++) {
        if (strcmp(argv[j], "<") == 0 && argv[j + 1] != NULL) {
            FILE *in = fopen(argv[j + 1], "r");
            if (!in) {
                perror("fopen (redirection entrée)");
                exit(EXIT_FAILURE);
            }
            dup2(fileno(in), STDIN_FILENO);
            fclose(in);
            // Supprimer le token "<" et le nom du fichier de argv
            int k = j;
            while (argv[k + 2] != NULL) {
                argv[k] = argv[k + 2];
                k++;
            }
            argv[k] = NULL;
            j--; // Revenir en arrière pour vérifier de nouveau cet index
        } else if (strcmp(argv[j], ">") == 0 && argv[j + 1] != NULL) {
            FILE *out = fopen(argv[j + 1], "w");
            if (!out) {
                perror("fopen (redirection sortie)");
                exit(EXIT_FAILURE);
            }
            dup2(fileno(out), STDOUT_FILENO);
            fclose(out);
            // Supprimer le token ">" et le nom du fichier de argv
            int k = j;
            while (argv[k + 2] != NULL) {
                argv[k] = argv[k + 2];
                k++;
            }
            argv[k] = NULL;
            j--; // Revenir en arrière pour vérifier de nouveau cet index
        }
    }
}

// Exécution d'une commande 
void executer_commande(char *argv[]) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    }
    if (pid == 0) {
        gerer_redirections(argv);
        if (execvp(argv[0], argv) < 0) {
            perror("execvp");
            exit(EXIT_FAILURE);
        }
    } else {
        int status;
        waitpid(pid, &status, 0);
    }
}

// Exécution d'une chaîne de commandes séparée par des pipes
void executer_pipe(char *argv[]) {
    // Compter le nombre de pipes présents
    int nb_pipes = 0;
    for (int i = 0; argv[i] != NULL; i++) {
        if (strcmp(argv[i], "|") == 0) {
            nb_pipes++;
        }
    }
    // S'il n'y a pas de pipe, exécuter la commande normalement
    if (nb_pipes == 0) {
        executer_commande(argv);
        return;
    }
    
    int num_cmd = nb_pipes + 1;
    // Créer un tableau pour stocker les différentes commandes sans les pipes
    char **cmds[num_cmd];
    int current_cmd = 0;
    cmds[current_cmd] = argv;
    for (int i = 0; argv[i] != NULL; i++) {
        if (strcmp(argv[i], "|") == 0) {
            argv[i] = NULL; 
            cmds[++current_cmd] = &argv[i + 1];  
        }
    }
    
    // Créer les descripteurs pour les pipes (2 par pipe)
    int pipefds[2 * nb_pipes];
    for (int i = 0; i < nb_pipes; i++) {
        if (pipe(pipefds + i*2) < 0) {
            perror("pipe");
            exit(EXIT_FAILURE);
        }
    }
    
    // Exécuter chaque commande du pipeline
    for (int i = 0; i < num_cmd; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }
        if (pid == 0) {
            // Pour les commandes autres que la première, rediriger l'entrée du pipe précédent
            if (i != 0) {
                dup2(pipefds[(i - 1) * 2], STDIN_FILENO);
            }
            // Pour les commandes autres que la dernière, rediriger la sortie vers le pipe courant
            if (i != num_cmd - 1) {
                dup2(pipefds[i * 2 + 1], STDOUT_FILENO);
            }
            // Fermer tous les descripteurs de pipe dans le processus enfant
            for (int j = 0; j < 2 * nb_pipes; j++) {
                close(pipefds[j]);
            }
            // Gérer les éventuelles redirections (< et >) propres à cette commande
            gerer_redirections(cmds[i]);
            if (execvp(cmds[i][0], cmds[i]) < 0) {
                perror("execvp");
                exit(EXIT_FAILURE);
            }
        }
    }
    // Dans le parent, fermer tous les descripteurs de pipe
    for (int i = 0; i < 2 * nb_pipes; i++) {
        close(pipefds[i]);
    }
    // Attendre la fin de tous les processus enfants
    for (int i = 0; i < num_cmd; i++) {
        wait(NULL);
    }
}


void executer_commande_bg(char *argv[], int background) {
    if (background) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }
        if (pid == 0) {
            gerer_redirections(argv);
            if (execvp(argv[0], argv) < 0) {
                perror("execvp");
                exit(EXIT_FAILURE);
            }
        } else {
            printf("[background] pid: %d\n", pid);
        }
    } else {
        executer_commande(argv);
    }
}

// fonctiion copie fichier 
int copiefichier(const char *nomsource, const char *nomcible) {
    int fsource = open(nomsource, O_RDONLY);
    if (fsource < 0) {
        perror("open source");
        return -1;
    }

    int fcible = open(nomcible, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fcible < 0) {
        perror("open cible");
        close(fsource);
        return -1;
    }

    struct stat infos;
    fstat(fsource, &infos); 
    fchmod(fcible, infos.st_mode);

    char buffer[4096];
    ssize_t r, w;
    int i;

    while ((r = read(fsource, buffer, sizeof(buffer))) > 0) {
        i = 0;
        while (r > 0) {
            w = write(fcible, buffer + i, r);
            r -= w;
            i += w;
        }
    }

    close(fsource);
    close(fcible);
    return 0;
}

//chemin
char *chemin(const char *dossier, const char *fichier) {
    int ldossier = strlen(dossier);
    int lfichier = strlen(fichier);
    char *chemin = (char *)malloc(ldossier + lfichier + 2);

    strcpy(chemin, dossier);
    if (ldossier != 0 && dossier[ldossier - 1] != '/') {
        strcat(chemin, "/");
    }
    strcat(chemin, fichier);

    return chemin;
}

//fonction copie dossier
void copiedossier(const char *dossiersource, const char *dossiercible) {
    DIR *dossier = opendir(dossiersource);
    if (!dossier) {
        perror("opendir");
        return;
    }

    struct stat infos;
    stat(dossiersource, &infos);
    mkdir(dossiercible, 0777);
    chmod(dossiercible, infos.st_mode);

    struct dirent *entree;

    while ((entree = readdir(dossier)) != NULL) {
        if (strcmp(entree->d_name, ".") == 0 || strcmp(entree->d_name, "..") == 0)
            continue;

        char *source = chemin(dossiersource, entree->d_name);
        char *cible = chemin(dossiercible, entree->d_name);

        stat(source, &infos);
        if (S_ISDIR(infos.st_mode)) {
            copiedossier(source, cible);
        } else {
            copiefichier(source, cible);
        }

        free(source);
        free(cible);
    }

    closedir(dossier);
}

//fonction copier
void copier(const char *source, const char *destination) {
    struct stat infos;
    if (stat(source, &infos) != 0) {
        fprintf(stderr, "Fichier ou dossier source incorrect\n");
        return;
    }

    if (S_ISDIR(infos.st_mode)) {
        copiedossier(source, destination);
        printf("Le dossier \"%s\" a bien été copié vers \"%s\".\n", source, destination);
    } else {
        copiefichier(source, destination);
        printf("Le fichier \"%s\" a bien été copié vers \"%s\".\n", source, destination);
    }
}


int main(void) {
    char commande[MAX_COMMAND_LEN];
    char *argv[MAX_ARGS];

    while (1) {
        // Récupérer les processus lancés en arrière-plan qui sont terminés
        while (waitpid(-1, NULL, WNOHANG) > 0)
            ;

        // Affichage du shell
        printf("Ahmed&Yanis_Shell> ");
        fflush(stdout);

        // Lecture de la commande 
        if (fgets(commande, MAX_COMMAND_LEN, stdin) == NULL) {
            printf("\n");
            break;
        }

        // Retirer le '\n' final, s'il y'en a un
        size_t len = strlen(commande);
        if (len > 0 && commande[len - 1] == '\n') {
            commande[len - 1] = '\0';
        }

        // Si la commande est vide, recommencer la boucle
        if (strlen(commande) == 0)
            continue;

        // La commande "exit" permet de quitter le shell
        if (strcmp(commande, "exit") == 0)
            break;

        // Découper la commande en tokens et stocker les tokens dans argv
        decouper_commande(commande, argv);

        // Ligne composée uniquement d'espaces : rien à exécuter
        if (argv[0] == NULL)
            continue;

        // Gestion des commandes internes ("cd")
        if (strcmp(argv[0], "cd") == 0) {
            if (argv[1] == NULL) {
                fprintf(stderr, "Usage: cd <répertoire>\n");
            } else if (chdir(argv[1]) != 0) {
                perror("cd");
            }
            continue; 
        }

        //Commande copier cp 
        if (strcmp(argv[0], "cp") == 0) {
            int nb_arg = 0;
            while (argv[nb_arg] != NULL){
                nb_arg++;
            }

            if (nb_arg != 3) {
            fprintf(stderr, "Nombre d'arguments incorrect, entrez les noms des fichiers(ou dossier) source, puis de destination.\n");
            } 
            else {
            copier(argv[1], argv[2]);
            }
            continue;
            }


        // Vérification de la présence de pipes "|" dans la commande
        int pipe_present = 0;
        for (int i = 0; argv[i] != NULL; i++) {
            if (strcmp(argv[i], "|") == 0) {
                pipe_present = 1;
                break;
            }
        }

        // Vérification de la présence du token "&" pour l'exécution en background
        int background = 0;
        int nb_tokens = 0;
        while (argv[nb_tokens] != NULL)
            nb_tokens++;
        if (nb_tokens > 0 && strcmp(argv[nb_tokens - 1], "&") == 0) {
            background = 1;
            argv[nb_tokens - 1] = NULL; // Retirer le token "&"
            if (argv[0] == NULL)
                continue;
        }

        // Exécuter la commande :
        if (pipe_present) {
            executer_pipe(argv);
        } else {
            executer_commande_bg(argv, background);
        }
    }

    return 0;
}

