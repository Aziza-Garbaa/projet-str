# Désactive temporairement certains avertissements Python et leurs messages associés.
import warnings; warnings.filterwarnings("ignore")
# Importe la fonction de prédiction et les limites de configuration utilisées pour cette comparaison.
from wait_predictor import predict_wait_time, THRESHOLD_MIN, MAX_LANES

# Définit la capacité de service de chaque ligne en passagers traités par minute.
SERVICE = 3.0            
  # minutes entre décision et ouverture effective d'une ligne
OPEN_DELAY = 2         
# règle fixe : alerte si la file dépasse 100 personnes
FIXED_QUEUE_LIMIT = 100  
# Définit la durée totale de chaque simulation en minutes.
DURATION = 40           

# Déclare une fonction qui simule l'évolution d'une file avec une politique donnée.
def simulate(policy, q0, lanes0, arrival):
    # Initialise la file, le nombre de lignes, les temps d'alerte/ouverture et le pic d'attente.
    q, lanes, t_alert, t_open, peak = q0, lanes0, None, None, 0.0
    # Parcourt chaque minute de la durée simulée, incluant le temps zéro.
    for t in range(DURATION + 1):
        # Calcule l'attente actuelle à partir du nombre de personnes et de la capacité totale.
        wait_now = q / (lanes * SERVICE)         
        # Met à jour le pic d'attente si l'attente de cette minute est plus élevée.
        peak = max(peak, wait_now)
        # Vérifie si aucune alerte n'a encore été déclenchée.
        if t_alert is None:
            # Sélectionne la règle fixe lorsque la politique demandée est "fixe".
            if policy == "fixe":
                # Déclenche l'alerte dès que la file dépasse strictement la limite configurée.
                trig = q > FIXED_QUEUE_LIMIT
            # Sélectionne sinon la règle basée sur le prédicteur IA.
            else:
                # Convertit la file en entier, puis compare la prédiction au seuil d'attente.
                trig = predict_wait_time(int(q), lanes, arrival)[0] >= THRESHOLD_MIN
            # Exécute les actions suivantes lorsqu'une alerte est déclenchée.
            if trig:
                # Enregistre la minute où l'alerte a été déclenchée.
                t_alert = t
                # Planifie l'ouverture d'une ligne si le maximum autorisé n'est pas atteint.
                if lanes < MAX_LANES:
                    # Place l'ouverture après le délai configuré.
                    t_open = t + OPEN_DELAY
        # Vérifie qu'une ouverture est planifiée, que son délai est arrivé et que la ligne initiale peut être ajoutée.
        if t_open is not None and t >= t_open and lanes == lanes0 and lanes < MAX_LANES:
            # Ajoute une ligne supplémentaire à la capacité de service.
            lanes += 1                            
        # Calcule la nouvelle file en ajoutant les arrivées, retirant les passagers servis et évitant une valeur négative.
        q = max(0.0, q + (arrival - lanes * SERVICE))  
    # Retourne la minute d'alerte et le pic d'attente observé pendant la simulation.
    return t_alert, peak

# Crée le dictionnaire des scénarios à comparer.
scenarios = {
    # Nomme chaque scénario et associe la file initiale, le nombre de lignes et le taux d'arrivée.
    "A : montée rapide (30 pers., 2 lignes, 12/min)": (30, 2, 12),
    "B : montée lente (40 pers., 3 lignes, 12/min)": (40, 3, 12),
    "C : file stable mais longue (110 pers., 4 lignes, 12/min)": (110, 4, 12),
}
# Parcourt chaque scénario avec son nom, sa file initiale, ses lignes et ses arrivées.
for name, (q0, l0, a) in scenarios.items():
    # Affiche le titre du scénario en cours.
    print(name)
    # Parcourt les deux politiques de déclenchement à comparer.
    for pol in ("fixe", "ia"):
        # Exécute la simulation et récupère la minute d'alerte ainsi que le pic d'attente.
        ta, pk = simulate(pol, q0, l0, a)
        # Affiche les résultats formatés de cette politique pour le scénario en cours.
        print("   ", pol, "| alerte à t =", ta, "min | pic d'attente =", round(pk, 1), "min")