#include <stdio.h>
#include <stdlib.h>

//-------------------------------------------------------------------------------------------------------------------------------------------

#define kErr_PasErr 0
#define kErr_NbParamCom -1
#define kErr_LectureFichier -2
#define kErr_CreationFichier -3
#define kErr_EcritureFichier -4
#define kErr_nbElementsFichier -5
#define kErr_AllocMem -6
#define kErr_ParamLargHautInvalides -7
#define kErr_ParamProfInvalide -8
#define kErr_PixelIncorrect -9
#define kErr_PasAssezPixels -10
#define kErr_AucuneTrace -11
#define kErr_TropTraces -12
#define kErr_AucunCorner -13
#define kErr_TropCorners -14

//-------------------------------------------------------------------------------------------------------------------------------------------

// Structure stockant les coordonnées d'un pixel
typedef struct{
    int x;
    int y;
} Pixel;

// Structure stockant les coordonnées (x,y) d'une trace (minimum 50, maximum 300 pixels)
typedef struct{
    Pixel pixels[300];
    short curseur;
} Trace;

// Structure stockant les coordonnées (x,y) des 4 points de contrôle
typedef struct{
    Pixel coord_points_controle[4];
    short curseur;
} Ensemble_points_controle;

// Structure stockant les coordonnées des 5 traces
typedef struct{
    Trace coord_traces[5];
} Ensemble_traces;

// Structure stockant la couleur et le nombre de pixels d'une trace
typedef struct{
    unsigned int couleur;
    unsigned int nb_pixels;
} Element_traces;

// Fonction pour le tri croissant
int comparaison(const void *a, const void *b) {
    Element_traces *ea = (Element_traces *)a;
    Element_traces *eb = (Element_traces *)b;

    // Tri décroissant par nb_pixels
    return (eb->nb_pixels - ea->nb_pixels);
}
// Fonction calculant les coordonnées d'un pixel
Pixel calcul_coord_pixels(const unsigned indice, const short larg, const short haut){
    Pixel pixel;
    pixel.x = indice % larg; 
    pixel.y = haut - indice / larg; // Inversion de la coordonnée Y pour le traitement LabVIEW
    return pixel;
}

//-------------------------------------------------------------------------------------------------------------------------------------------

int main(int argc, const char *argv[]){

    //Création de tous les pointeurs
    FILE *f_pixmap = NULL;
    unsigned char *Pixmap = NULL;
    unsigned int *Histogramme = NULL;
    Element_traces *traces = NULL;
    FILE *f_traces = NULL;
    

    int erreur = kErr_PasErr;

    // Gestion erreur
    if(argc != 3){
        fprintf(stderr, "Nombre de paramètres dans la ligne de commande incorrect\n");
        erreur = kErr_NbParamCom;
        goto end;
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 1 : LECTURE DU FICHIER PIXMAP.BIN

    // Ouverture du fichier
    f_pixmap = fopen(argv[1], "rb");

    //Gestion erreur
    if (f_pixmap == NULL){
        fprintf(stderr, "Erreur d'ouverture du fichier 'Pixmap'\n");
        erreur = kErr_LectureFichier;
        goto end;
    }

    // Lecture des informations concernant la taille de l'image
    short prof, larg, haut;
    fread(&prof, sizeof(short), 1, f_pixmap);
    fread(&larg, sizeof(short), 1, f_pixmap);
    fread(&haut, sizeof(short), 1, f_pixmap);

    // Gestion erreurs
    if (prof != 8){
        fprintf(stderr, "Erreur : profondeur (%d) négative\n", prof);
        erreur = kErr_ParamProfInvalide;
        goto end;
    }

    if (larg < 100 || larg > 1000){
        fprintf(stderr, "Erreur : largeur (%d) en dehors des bornes [100, 1000]\n", larg);
        erreur = kErr_ParamLargHautInvalides;
        goto end;
    }

    if (haut < 100 || haut > 1000){
        fprintf(stderr, "Erreur : hauteur (%d) en dehors des bornes [100, 1000]\n", haut);
        erreur = kErr_ParamLargHautInvalides;
        goto end;
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 2 : LECTURE LES PIXELS DE L'IMAGE ET LES STOCKER DANS UN TABLEAU DYNAMIQUE

    int taille = larg * haut;

    // Initialisation de Pixmap, tableau dynamique stockant les pixels
    Pixmap = malloc(taille * sizeof(unsigned char));
    
    //Gestion erreur
    if (Pixmap == NULL){
        fprintf(stderr, "Erreur : allocation mémoire impossible pour 'Pixmap'\n");
        erreur = kErr_AllocMem;
        goto end;
    }

    // Lecture des pixels et stockagage dans Pixmap
    size_t nb_pixels_lus = fread(Pixmap, sizeof(unsigned char), taille, f_pixmap);

    // Gestion erreurs
    if (nb_pixels_lus != taille){
        fprintf(stderr, "Erreur : %zu pixels lus, mais %d étaient attendus\n", nb_pixels_lus, taille);
        if (nb_pixels_lus < taille){
            fprintf(stderr, "-> %zu pixels manquants\n", taille - nb_pixels_lus);
            erreur = kErr_PasAssezPixels;
            goto end;
        }
        else{
            fprintf(stderr, "-> Pixels en plus, perdus\n");
        }
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 3 : CREATION DE L'HISTOGRAMME DES COULEURS

    // Initialisation de l'histogramme, un tableau dynamique vide de 256 cases
    Histogramme = (unsigned int *)calloc(256, sizeof(unsigned int));
    
    // Gestion erreur
    if (Histogramme == NULL){
        fprintf(stderr, "Erreur : allocation mémoire impossible pour 'Histogramme'\n");
        erreur = kErr_AllocMem;
        goto end;
    }

    // Remplissage de l'histogramme pour que chaque case contienne le nombre de pixels de la couleur associée à l'indice de la case
    for (unsigned int i = 0; i < taille; i++){

        // Gestion erreur
        if ((Pixmap[i] < 0) || (Pixmap[i] > 255)){
            fprintf(stderr, "Erreur : La valeur d'un pixel est incorrecte\n");
            erreur = kErr_PixelIncorrect;
            goto end;
        }

        Histogramme[Pixmap[i]]++;
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 4 : PARCOURIR L'HISTOGRAMME ET IDENTIFIER LES ENTREES/COULEURS D'INTERÊT

    // Initialisation de traces, un tableau dynamique vide stockant la couleur et le nombre de pixels des traces
    traces = (Element_traces *)malloc(0);
    
    // Gestion erreur
    if (traces == NULL){
        fprintf(stderr, "Erreur : allocation mémoire impossible pour 'traces'\n");
        erreur = kErr_AllocMem;
        goto end;
    }

    int nb_traces = 0;

    // Création de points_controle stockant la couleur des points de contrôle
    unsigned int points_controle = -1;
    int nb_points_controle = 0;

    //Determination des traces et des points de controle  
    for (unsigned int i = 0; i < 256; i++){
        // Remplissage de traces
        if (Histogramme[i] >= 50 && Histogramme[i] <= 300){
            traces = (Element_traces *)realloc(traces, (nb_traces + 1) * sizeof(Element_traces));
            
            // Gestion erreur
            if (traces == NULL){
                fprintf(stderr, "Erreur : réallocation mémoire impossible pour 'traces'\n");
                erreur = kErr_AllocMem;
                goto end;
            }

            traces[nb_traces].nb_pixels = Histogramme[i];
            traces[nb_traces].couleur = i;
            ++nb_traces;
        }

        // Determination de la couleur des points de contrôle et du nombre de points de contrôle
        if (Histogramme[i] == 4){
            if (nb_points_controle == 0){
                points_controle = i;
            }
            ++nb_points_controle;
        }
    }

    // Tri décroissant des valeurs des traces et des indices correspondant. Les 5 premiers éléments sont les traces à conserver
    if (nb_traces > 0){
        qsort(traces, nb_traces, sizeof(Element_traces), comparaison);
    }

    // Gestion erreurs 
    // Il n'y a pas le bon nombre de points de contrôle
    if (nb_points_controle != 1){
        if (nb_points_controle < 1){
            fprintf(stderr, "Erreur : aucun point de contôle\n");
            erreur = kErr_AucunCorner;
        }
        else{
            fprintf(stderr, "Erreur : %d points de contôle, il y en a %d en trop\n", nb_points_controle, nb_points_controle - 1);
            erreur = kErr_TropCorners;
        }
        goto end;
    }

    // Il n'y a pas 5 traces
    if (nb_traces != 5){
        if (nb_traces < 1){
            fprintf(stderr, "Erreur : aucune trace\n");
            erreur = kErr_AucuneTrace;
            goto end;
        }
        if (nb_traces > 5 ){
            if (nb_traces > 10){
                fprintf(stderr, "Erreur : %d traces, il y en a %d en trop\n ", nb_traces, nb_traces - 10);
                erreur = kErr_TropTraces;
                goto end;
            }
            else { 
                fprintf(stderr, "Warning : %d traces, il y en a %d en trop et non prise en compte\n ", nb_traces, nb_traces - 5);
                nb_traces = 5 ; 
            }  
        }
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 5 : PARCOURIR A NOUVEAU L'HISTOGRAMME ET MEMORISER LES COORDONNEES DES COULEURS D'INTERÊT

    // Sauvegarde des coordonnées des 4 points de contrôle dans ensemble_coord_points_controle
    Ensemble_points_controle ensemble_coord_points_controle;
    ensemble_coord_points_controle.curseur = 0;

    // Sauvegarde des coordonnées des traces dans ensemble_coord_traces
    Ensemble_traces ensemble_coord_traces;
    for (unsigned int i = 0; i < nb_traces; ++i){
        ensemble_coord_traces.coord_traces[i].curseur = 0;
    }

    // Remplissage d'ensemble_coord_points_controle & ensemble_coord_traces
    for (unsigned int i = 0; i < taille; ++i){
        if (Pixmap[i] == points_controle){
            Pixel pixel = calcul_coord_pixels(i, larg, haut);
            ensemble_coord_points_controle.coord_points_controle[ensemble_coord_points_controle.curseur] = pixel;
            ++ensemble_coord_points_controle.curseur;
        }
        for (unsigned int k = 0; k < nb_traces; ++k){
            if (Pixmap[i] == traces[k].couleur){
                Pixel pixel = calcul_coord_pixels(i, larg, haut);
                ensemble_coord_traces.coord_traces[k].pixels[ensemble_coord_traces.coord_traces[k].curseur] = pixel;
                ++ensemble_coord_traces.coord_traces[k].curseur;
            }
        }
    }

    //-------------------------------------------------------------------------------------------------------------------------------------------
    // ETAPE 6 : SAUVEGARDER LES DONNÉES

    // Initialisation du fichier de sauvegarde, 'Traces.txt'
    f_traces = fopen("Traces.txt", "w+");
    
    //Gestion erreur
    if (f_traces == NULL){
        fprintf(stderr, "Erreur : Erreur lors de la création du fichier 'Traces.txt'");
        erreur = kErr_CreationFichier;
        goto end;
    }

    // Ecriture des coordonées des Corners dans 'Traces.txt'
    fprintf(f_traces, "Corners= [\n");
    for (unsigned int i = 0; i < 4; ++i){
        fprintf(f_traces, "%d, %d;\n", ensemble_coord_points_controle.coord_points_controle[i].x, ensemble_coord_points_controle.coord_points_controle[i].y);
    }
    fprintf(f_traces, "];\n\n");

    // Ecriture des coordonées des pixels de chaque trace dans 'Traces.txt'
    for (unsigned int i = 0; i < nb_traces; i++){
        fprintf(f_traces, "C%d= [\n", i);
        for (unsigned int j = 0; j < ensemble_coord_traces.coord_traces[i].curseur; j++){
            fprintf(f_traces, "%d, %d;\n", ensemble_coord_traces.coord_traces[i].pixels[j].x, ensemble_coord_traces.coord_traces[i].pixels[j].y);
        }
        fprintf(f_traces, "]; \n\n");
    }

    // Ecriture de l'ensemble des noms des traces dans 'Traces.txt'
    fprintf(f_traces, "T ={");
    for (unsigned int i = 0; i < nb_traces; i++){
        fprintf(f_traces, "C%d ", i);
    }
    fprintf(f_traces, "};\n\n");

    //Eciture de la couleur des corners dans le terminal
    fprintf(stdout, "C: %u\n", points_controle);

    //Ecriture des couleurs des traces dans le terminal
    fprintf(stdout, "T: ");
    for(unsigned int i = 0; i<nb_traces ; i++){
        fprintf(stdout, "%u ", traces[i].couleur);
    }

    //Gestion erreurs
    //Erreur d'écriture dans 'Traces.txt' 
    int nb_lignes_comptees = 1 ; 
    rewind(f_traces);
    char c = fgetc(f_traces); 
    while (c != EOF ){
        if (c == '\n'){ 
            ++nb_lignes_comptees ;
        }
        c = fgetc(f_traces);
    }
    if(nb_lignes_comptees == 0){
        fprintf(stderr, "Erreur : Erreur lors de l'écriture dans le fichier 'Traces.txt'");
        erreur = kErr_EcritureFichier;
        goto end;
    }

    //Vérification du nombre de lignes dans 'Traces.txt' 
    int nb_lignes_attendu = 10;
    for (unsigned int i = 0; i < nb_traces; ++i){
        nb_lignes_attendu += (ensemble_coord_traces.coord_traces[i].curseur + 3);
    }
    
    if (nb_lignes_attendu != nb_lignes_comptees){
        fprintf(stderr, "Erreur : Elements manquants dans le fichier 'Traces.txt'");
        erreur = kErr_nbElementsFichier;
        goto end;
    }

// Gestion erreur :
end:

    // Libérer la mémoire allouée
    free(Pixmap);
    free(Histogramme);
    free(traces);

    // Fermeture des fichiers, si ouverts
    if (f_pixmap != NULL){
        fclose(f_pixmap);
    }
    if (f_traces != NULL){
        fclose(f_traces);
    }
    
    return erreur;

}