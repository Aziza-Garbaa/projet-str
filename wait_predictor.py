"""Module IA : prédiction du temps d'attente aux contrôles de sécurité + décision."""
import time
from pathlib import Path
import joblib
import pandas as pd

MODEL_PATH = Path(__file__).parent / "model_wait_time.joblib"
_MODEL = joblib.load(MODEL_PATH)          # chargé UNE seule fois au démarrage
# Liste ordonnée des trois caractéristiques nécessaires à une prédiction.
FEATURES = ["queue_count", "open_lanes", "arrival_rate_per_min"]
# Appel de chauffe : prépare le modèle avant les vraies mesures de performance.
_MODEL.predict(pd.DataFrame([[0, 1, 2.0]], columns=FEATURES))  

# Nombre total maximal de lignes pouvant être ouvertes dans la zone.
MAX_LANES = 6          
# Temps d'attente estimé à partir duquel une alerte est déclenchée.
THRESHOLD_MIN = 15.0  

CRITICAL_FACTOR = 1.5  # CRITICAL si attente >= 1.5 x seuil


# Définition de la fonction chargée d'estimer le temps d'attente.
def predict_wait_time(queue_count, open_lanes, arrival_rate_per_min):
    """Retourne (attente estimée en min, temps d'inférence en ms)."""
    # Vérification des valeurs : les nombres négatifs et les lignes hors limites sont refusés.
    if queue_count < 0 or arrival_rate_per_min < 0 or not (1 <= open_lanes <= MAX_LANES):
        # Arrêt de la fonction avec un message d'erreur si une entrée est invalide.
        raise ValueError("entrées hors plage")
    # Début du chronométrage juste avant la préparation et la prédiction.
    t0 = time.perf_counter()
    # Création d'une ligne pandas avec les noms de caractéristiques attendus par le modèle.
    x = pd.DataFrame([[queue_count, open_lanes, arrival_rate_per_min]], columns=FEATURES)
    # Prédiction du temps, conversion en nombre flottant, puis correction pour éviter une attente négative.
    wait = max(0.0, float(_MODEL.predict(x)[0]))
    # Calcul du temps écoulé en millisecondes depuis t0.
    ms = (time.perf_counter() - t0) * 1000
    # Arrondi de l'attente à deux décimales et du temps d'inférence à trois décimales.
    return round(wait, 2), round(ms, 3)


# Définition de la fonction qui transforme une estimation en action opérationnelle.
def decide_action(wait_min, open_lanes, max_lanes=MAX_LANES):
    """Décision à partir de l'attente estimée : (action, niveau de priorité).
    max_lanes = nombre de lignes pouvant être ouvertes au total (fourni par la gestion
    des ressources ; par défaut MAX_LANES)."""
    # Si l'attente reste sous le seuil, aucune alerte ni action n'est nécessaire.
    if wait_min < THRESHOLD_MIN:
        # Retour direct de l'action normale dans ce cas.
        return "NO_ACTION", "NORMAL"
    # Détermine CRITICAL lorsque l'attente atteint 22,5 minutes, sinon HIGH.
    priority = "CRITICAL" if wait_min >= CRITICAL_FACTOR * THRESHOLD_MIN else "HIGH"
    # Vérifie qu'au moins une ligne supplémentaire peut encore être ouverte.
    if open_lanes < max_lanes:
        # Demande une alerte avec recommandation d'ouverture d'une ligne supplémentaire.
        return "ALERT_AND_RECOMMEND_EXTRA_LANE", priority
    # Retourne une alerte sans recommandation possible lorsque toutes les lignes sont ouvertes.
    return "ALERT_NO_LANE_AVAILABLE", priority


# Définition de la fonction qui traite un événement complet reçu par le module.
def process_event(msg):
    """Traite un message QUEUE_UPDATE (dict) et retourne le message de sortie IA."""
    # Récupère les trois valeurs du message et lance la prédiction du temps d'attente.
    wait, ms = predict_wait_time(msg["queue_count"], msg["open_lanes"], msg["arrival_rate_per_min"])
    # Construit le résultat en conservant l'identifiant de l'événement source.
    return {"event_id": msg["event_id"], "wait_time_estimate_min": wait, "model_inference_ms": ms}


# Exécute le bloc de démonstration uniquement si ce fichier est lancé directement.
if __name__ == "__main__":
    # Exemple de message QUEUE_UPDATE simulant une mise à jour reçue depuis le nœud sécurité.
    msg = {"event_id": "QUEUE-001", "event_type": "QUEUE_UPDATE", "origin": "security_node",
           "timestamp": "2026-12-07T10:05:00", "queue_count": 80, "open_lanes": 2,
           "arrival_rate_per_min": 12}
    # Traitement du message exemple pour produire une estimation.
    out = process_event(msg)
    # Affichage de l'identifiant, du temps estimé et du temps d'inférence.
    print(out)
    # Affichage de l'action recommandée et de sa priorité pour cet exemple.
    print(decide_action(out["wait_time_estimate_min"], msg["open_lanes"]))

# Définition de la fonction construisant un message de décision respectant le contrat JSON.
def make_decision_message(event_id, wait_min, open_lanes, timestamp, max_lanes=MAX_LANES):
    """Construit le message de décision du contrat commun (JSON)."""
    # Calcule l'action et la priorité à partir de l'attente estimée.
    action, priority = decide_action(wait_min, open_lanes, max_lanes)
    # Utilise une raison explicative différente selon l'action choisie.
    if action == "NO_ACTION":
        # Explique qu'il n'y a pas d'alerte parce que le seuil n'est pas atteint.
        reason = "Predicted wait below threshold"
    elif action == "ALERT_NO_LANE_AVAILABLE":
        # Explique que le seuil est atteint mais qu'aucune ligne supplémentaire n'est disponible.
        reason = "Predicted wait exceeds threshold, no extra lane available"
    else:
        # Explique que le seuil est atteint et qu'une recommandation peut être faite.
        reason = "Predicted wait exceeds threshold"
    # Assemble toutes les informations dans le dictionnaire retourné.
    return {"event_id": event_id, "action": action, "priority": priority,
            "reason": reason, "timestamp": timestamp}