
#include "stdafx.h"
#include "SpaceMonger.h"
#include "lang.h"

static const wchar_t *densitynames[] = {
	L"Petit Peu de Fichiers", L"Peu de Fichiers", L"Normal", L"Beaucoup de Fichiers",
	L"Très Beaucoup de Fichiers", L"Trop de Fichiers",
};

static const wchar_t *uscolornames[] = {
	L"Arc-en-Ceil", L"Colours de Windows", L"Blanc", L"Gris Clair", L"Gris Foncé",
	L"Rouge", L"Orange", L"Jaune", L"Vert", L"Aqua", L"Bleu", L"Violette",
};

static const wchar_t *monthnames[] = {
	L"Jan", L"Fev", L"Mars", L"Avril", L"Mai", L"Juin",
	L"Juil", L"Août", L"Sep", L"Oct", L"Nov", L"Dec",
};

static const wchar_t *attribnames[] = {
	L"Arch", L"Compress", L"Dossier", L"Encrypt", L"Caché", L"Pas-au-ligne",
	L"Lire-Seulement", L"Reparse-Pt", L"Clairsemé", L"Système", L"Temp",
};

Lang LangFr = {
	IDR_TOOLBAR_FR,
	L"De SpaceMonger",
	L"CE PROGRAMME EST FREEWARE.",
	L"«You may distribute this program freely.  Because this program is"
		L" free, the author cannot and will not assume responsibility"
		L" for this program's behavior.  There are no warranties of any"
		L" kind, expressed or implied, on this product.»",
	L"Une continuation indépendante du SpaceMonger classique.",
	L"Mainteneur actuel : Johnny J. Andersen (Anderki.dk)",
	L"Site &Web du projet",
	L"Signaler un &bogue",
	L"SpaceMonger n'a pas pu ouvrir cette adresse :\n%s",
	L"D'accord", L"Annul",
	L"octets", L"Ko", L"Mo", L"Go",
	L"<l'Espace Libre: %d,%d%%>",
	L"&Vrombir\t+", L"&Démarrer\t-", L"Ajuster à l'Écran\tCtrl+A, Maj+Z", L"Ouvrir\tEntrée, O, Ctrl+O", L"Supprimer\tSuppr",
	L"&Ouvrir un Disque...", L"Rafraîchir\tF5, Maj+F5", L"&Montrer l'Espace Libre\tF",
	L"%lu,%01lu%%", L"%lu,%01lu %s",
	L"Total", L"Libre", L"Fichiers Totals:", L"Dossiers Totals:", L"Fichiers Trouvés:", L"Dossiers Trouvés:",
	',', '.',
	densitynames, uscolornames, monthnames, attribnames,
	L"Effacer...",
	L"Choisir un Disque",
	L"Scruter le Disque...",
	L"Configuration de SpaceMonger",
	L"Orientation des Fichiers", L"Densité:", L"Orient:", L"Horz", L"Égale", L"Vert",
	L"Colours", L"Fichiers", L"Dossiers",
	L"«ToolTips»", L"Montrer Nom «ToolTips»", L"Montrer Info «ToolTips»", L"Délai:", L"msec",
	L"Sentier", L"Nom-fichier", L"Petit Icon", L"Icon", L"Date/Heure", L"Octets", L"Attributs",
	L"Autres Options",
	L"Auto-Rouvrir à Effacer", L"Pas de Command «Effacer»",
	L"Vrombir Animé", L"Souvenir Position du Window",
	L"Montrer les Boites «Rollovers»",
	L"Propriétés\tAlt+Entrée",
	L"L'analyse n'a pas pu aboutir (erreur Windows %lu).",
	L"Analyse incomplète : %llu dossiers n'ont pas pu être entièrement analysés (première erreur Windows %lu). Les tailles peuvent être sous-estimées.",
	L"Analyse terminée avec %llu dossiers ignorés. Les tailles peuvent être sous-estimées.",
	L"Ignorés : %llu",
	L"Détails de l'analyse",
	L"%llu dossiers ont été ignorés ; %llu chemins sont affichés.",
	L"Copier les chemins",
	L"Indisponible (estimation)",
	L"&Connecter un Lecteur Réseau...", L"&Déconnecter un Lecteur Réseau...",
	L"SpaceMonger : Mode d'Urgence",
	L"Une erreur s'est produite au démarrage de SpaceMonger et votre"
		L" configuration enregistrée semble endommagée.\n\n"
		L"Oui :  Continuer en Mode d'Urgence avec les réglages par défaut"
		L" (aucune modification ne sera enregistrée).\n"
		L"Non :  Fermer SpaceMonger.",
	L" (Mode d'Urgence)",
	L"Option de ligne de commande non reconnue ou invalide :\n«%s»\n\n"
		L"Lancez SpaceMonger avec --help pour l'aide.",
	L"Ligne de Commande SpaceMonger",
	L"Usage :  spacemonger [options] [chemin]\n\n"
		L"Options :\n"
		L"  -c, --config FICHIER  Enregistrer les réglages dans FICHIER au\n"
		L"                        lieu du registre ou de SpaceMonger.ini.\n"
		L"  --maximized           Démarrer avec la fenêtre agrandie.\n"
		L"  --minimized           Démarrer avec la fenêtre réduite.\n"
		L"  --hidden              Démarrer avec la fenêtre cachée.\n"
		L"  -h, --help            Afficher cette aide et quitter.\n\n"
		L"Si un chemin est donné, SpaceMonger analysera immédiatement le\n"
		L"disque ou le dossier qu'il désigne.",
	L"SpaceMonger n'a pas pu analyser le chemin «%s».",
	L"Lecteurs", L"Arbre de Dossiers", L"Favoris", L"Récents",
	L"&Ajouter l'emplacement actuel", L"&Retirer", L"&Retirer",
	L"Zoom sur le Contenant\t/, Ctrl+Z", L"Zoom Arrière\tRetour, [", L"Zoom Avant\tCtrl+Retour, ]",
	L"Ouvrir le Contenant", L"Ouvrir dans le Bloc-notes", L"Masquer\tH",
	L"Copier/Déplacer...\tC, M", L"Analyser le Dossier\tCtrl+F5", L"Copier les Noms vers le Presse-papiers",
	L"Copier la sélection vers le dossier choisi ?\n\nOui = Copier\nNon = Déplacer\nAnnuler = Abandonner",
	L"Curseur : sélectionner fichiers et dossiers",
	L"Zoom sur Région : tracer un rectangle sur un dossier",
	L"Zoom Complet", L"Zoom Plus",
	L"Pas encore implémenté",
	L"Zoom Arrière", L"Zoom Avant", L"Rafraîchir",
	L"Montrer l'espace non analysé — G", L"Montrer l'espace libre — F",
	L"Carte Physique : organiser les fichiers par espace utilisé",
	L"Carte Logique : organiser les fichiers par leur taille apparente",
	L"Carte Union : afficher chaque fichier exactement pareil",
	L"Carte Log : afficher chaque fichier presque pareil, mais les gros un peu plus grands",
	L"Carte Dossiers : afficher les dossiers grands et les fichiers petits",
	L"Le lecteur %s: n'est pas disponible pour le moment. La liste a été actualisée.",
	L"L'analyse de «%s» n'a pas pu aboutir (erreur Windows %lu).",
	L"Supprimer définitivement\tCtrl+Suppr",
	L"Emplacement",
	L"Ouvrir dans SpaceMongerAI",
	L"Ajouter «Ouvrir dans SpaceMongerAI» aux menus de l'Explorateur",
	L"Enregistrer les résultats de l'analyse...", L"Ouvrir les résultats de l'analyse...",
	L"Résultats d'analyse SpaceMonger (*.smsnap)|*.smsnap|Tous les fichiers (*.*)|*.*||",
	L"SpaceMonger n'a pas pu enregistrer les résultats de l'analyse dans :\n%s\n\n(erreur %d)",
	L"SpaceMonger n'a pas pu ouvrir le fichier de résultats d'analyse :\n%s\n\n"
		L"Le fichier est peut-être endommagé ou d'une version incompatible. (erreur %d)",
};
