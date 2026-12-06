# Importation de NumPy : bibliothèque utilisée pour créer et manipuler les tableaux numériques.
import numpy as np
# Importation de pandas : bibliothèque utilisée pour créer un tableau de données et l'exporter en CSV.
import pandas as pd

# Graine aléatoire utilisée pour obtenir toujours les mêmes nombres aléatoires.
SEED = 42
# Nombre de lignes de données simulées qui seront générées.
N = 5000
# Nombre moyen de passagers traités par minute pour chaque ligne ouverte.
SERVICE_RATE = 3.0   
# on prédit l'attente d'un passager qui arrive dans 5 min
HORIZON_MIN = 5      

# Définition de la fonction qui calcule le temps d'attente théorique.
def wait_rule(queue_count, open_lanes, arrival_rate):
    # Calcul de la capacité totale de traitement selon le nombre de lignes ouvertes.
    capacity = open_lanes * SERVICE_RATE
    # Calcul de la longueur future de la file après 5 minutes, sans valeur négative.
    queue_future = np.maximum(0, queue_count + (arrival_rate - capacity) * HORIZON_MIN)
    # Conversion du nombre de passagers futurs en temps d'attente en minutes.
    return queue_future / capacity

# Création d'un générateur aléatoire initialisé avec la graine SEED.
rng = np.random.default_rng(SEED)
# Génération aléatoire du nombre de passagers déjà présents dans la file, entre 0 et 200.
queue_count = rng.integers(0, 201, N)
# Génération aléatoire du nombre de lignes ouvertes, entre 1 et 6.
open_lanes = rng.integers(1, 7, N)
# Génération aléatoire du taux d'arrivée des passagers, arrondi à une décimale.
arrival_rate = rng.uniform(2, 15, N).round(1)

# Calcul du temps d'attente réel théorique à partir des trois variables précédentes.
wait_true = wait_rule(queue_count, open_lanes, arrival_rate)
# Ajout d'une erreur relative de 8 % puis d'une erreur absolue de 0,5 minute pour simuler des mesures bruitées.
wait = wait_true * (1 + rng.normal(0, 0.08, N)) + rng.normal(0, 0.5, N)
# Les temps négatifs sont remplacés par zéro, puis les valeurs sont arrondies à deux décimales.
wait = np.clip(wait, 0, None).round(2)

# Création d'un tableau pandas contenant les variables d'entrée et le temps d'attente simulé.
df = pd.DataFrame({"queue_count": queue_count, "open_lanes": open_lanes,
                   "arrival_rate_per_min": arrival_rate, "wait_time_min": wait})
# Sauvegarde du tableau dans un fichier CSV nommé queue_data.csv, sans ajouter l'index pandas.
df.to_csv("queue_data.csv", index=False)
# Affichage dans la console des statistiques descriptives arrondies à deux décimales.
print(df.describe().round(2))