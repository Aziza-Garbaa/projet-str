
import warnings; warnings.filterwarnings("ignore")
from wait_predictor import predict_wait_time, decide_action

# Definit une liste de situations teste, chaque tuple contenant un nom, la taille de file, le nombre de lignes, le taux d'arrivee et le nombre de lignes disponibles.
cas = [("Sous le seuil", 30, 4, 6, 6),
       ("Au-dessus du seuil (cas du contrat)", 80, 2, 12, 6),
       ("Critique", 150, 2, 12, 6),
       ("Aucune ligne supplémentaire disponible", 150, 2, 12, 2)]   # 2 lignes utilisables seulement
# Parcourt chaque situation de la liste en separant ses valeurs dans cinq variables nommees.
for nom, q, l, a, dispo in cas:
    # Appelle le modele pour obtenir le temps d'attente prevu w et le temps d'attente moyen ms.
    w, ms = predict_wait_time(q, l, a)
    # Affiche les informations de la situation, le temps d'attente calcule et l'action recommandee.
    print(f"{nom:42s} file={q:3d} lignes={l} arr={a:2d} dispo={dispo} -> {w:5.2f} min -> {decide_action(w, l, dispo)}")