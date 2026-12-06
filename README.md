# Module IA : prédiction du temps d'attente aux contrôles de sécurité

Projet STR « AI Smart Airport » 
**Milestones 2 et 6**

## Rôle

À partir de l'état d'une file de contrôle (nombre de passagers en
attente, nombre de lignes ouvertes et débit d'arrivée), le module estime
le temps d'attente en minutes, puis décide s'il faut déclencher une
alerte et recommander l'ouverture d'une ligne supplémentaire lorsqu'une
ressource est disponible.

L'estimation est indicative et peut comporter une erreur : elle ne
constitue pas une garantie du temps d'attente réel ni du respect des
deadlines. Ces dernières sont gérées par l'ordonnanceur temps réel.

## Fichiers

  -----------------------------------------------------------------------
  Fichier                             Rôle
  ----------------------------------- -----------------------------------
  `generate_data.py`                  Génère 5 000 situations simulées
                                      (graine aléatoire 42) et crée
                                      `queue_data.csv`.

  `queue_data.csv`                    Jeu de données simulées utilisé
                                      pour l'entraînement et les tests.

  `preparation.py`                    Prépare les données, effectue la
                                      séparation train/test, entraîne les
                                      modèles (régression linéaire et
                                      arbre de décision), évalue les
                                      performances avec MAE/RMSE et
                                      mesure le temps d'inférence.
                                      Sauvegarde le modèle retenu dans
                                      `model_wait_time.joblib`.

  `wait_predictor.py`                 Interface du module :
                                      `predict_wait_time`,
                                      `decide_action` et `process_event`.

  `m6_situations.py`                  Teste quatre situations de décision
                                      : sous le seuil, au-dessus du
                                      seuil, situation critique et
                                      absence de ligne supplémentaire
                                      disponible.

  `m6_compare.py`                     Compare une règle fixe avec une
                                      décision basée sur l'IA.

  `model_wait_time.joblib`            Modèle retenu : arbre de décision
                                      de profondeur 9.

  `pred_vs_reel.png`                  Graphique comparant les temps
                                      d'attente prédits aux temps
                                      d'attente réels sur le jeu de test.
  -----------------------------------------------------------------------

## Installation

**Prérequis :** Python 3.x.

Installer les bibliothèques nécessaires :

``` bash
pip install pandas numpy scikit-learn joblib matplotlib
```

Versions utilisées :

-   Python : 3.13.1
-   scikit-learn : 1.8.0

Il est recommandé d'utiliser la même version de scikit-learn pour
entraîner et charger le modèle.

## Ordre d'exécution

Exécuter les commandes depuis le dossier contenant les fichiers du
projet :

1.  Génération des données :

``` bash
python generate_data.py
```

2.  Préparation des données, entraînement et évaluation :

``` bash
python preparation.py
```

3.  Test de l'interface de prédiction :

``` bash
python wait_predictor.py
```

4.  Test des situations de décision M6 :

``` bash
python m6_situations.py
```

5.  Comparaison entre la règle fixe et l'IA :

``` bash
python m6_compare.py
```

## Interface

### Message d'entrée

Le module reçoit un message de type `QUEUE_UPDATE` contenant les
informations sur la file d'attente :

``` json
{
  "event_id": "QUEUE-001",
  "event_type": "QUEUE_UPDATE",
  "origin": "security_node",
  "timestamp": "2026-12-07T10:05:00",
  "queue_count": 80,
  "open_lanes": 2,
  "arrival_rate_per_min": 12
}
```

### Variables utilisées

  ------------------------------------------------------------------------
  Variable                 Signification           Plage couverte par les
                                                   données d'entraînement
  ------------------------ ----------------------- -----------------------
  `queue_count`            Nombre de passagers en  0 à 200
                           attente                 

  `open_lanes`             Nombre de lignes        1 à 6
                           ouvertes                

  `arrival_rate_per_min`   Débit d'arrivée des     2 à 15
                           passagers par minute    
  ------------------------------------------------------------------------

Ces plages correspondent aux valeurs utilisées pour générer les données.
Les entrées situées en dehors de ces plages ne sont pas garanties
fiables, car l'arbre de décision ne réalise pas une extrapolation
fiable.

### Appel du module

``` python
from wait_predictor import process_event, decide_action

out = process_event(msg)

# Exemple de résultat :
# {
#     'event_id': 'QUEUE-001',
#     'wait_time_estimate_min': 16.93,
#     'model_inference_ms': ...
# }

action, priority = decide_action(
    out["wait_time_estimate_min"],
    msg["open_lanes"],
    max_lanes=6
)

# Exemple :
# ('ALERT_AND_RECOMMEND_EXTRA_LANE', 'HIGH')
```

La fonction `process_event` retourne l'identifiant de l'événement, le
temps d'attente estimé et le temps d'inférence.

La fonction `decide_action` retourne deux valeurs : l'action à effectuer
et son niveau de priorité.

`max_lanes` représente le nombre total de lignes pouvant être ouvertes
dans la zone. Cette information est fournie par le module de gestion des
ressources.

## Décision intelligente (M6)

Le seuil d'alerte est fixé à **15 minutes**. La priorité devient
`CRITICAL` lorsque le temps d'attente estimé atteint ou dépasse **22,5
minutes** (1,5 × 15).

  ----------------------------------------------------------------------------------
  Condition               Action                             Priorité
  ----------------------- ---------------------------------- -----------------------
  Temps estimé inférieur  `NO_ACTION`                        `NORMAL`
  à 15 min                                                   

  Temps estimé supérieur  `ALERT_AND_RECOMMEND_EXTRA_LANE`   `HIGH` ou `CRITICAL`
  ou égal à 15 min et une                                    
  ligne supplémentaire                                       
  est disponible                                             

  Temps estimé supérieur  `ALERT_NO_LANE_AVAILABLE`          `HIGH` ou `CRITICAL`
  ou égal à 15 min et                                        
  aucune ligne                                               
  supplémentaire n'est                                       
  disponible                                                 
  ----------------------------------------------------------------------------------

Le module ne commande pas directement l'ouverture d'une ligne. Il émet
une alerte et recommande une action. La disponibilité des ressources est
prise en compte avant de recommander une ligne supplémentaire.

## Résultats de l'évaluation (M2)

Le jeu de données contient **5 000 observations simulées**. Il est
séparé en deux parties : 80 % pour l'entraînement (4 000 observations)
et 20 % pour le test (1 000 observations).

Les résultats ci-dessous correspondent aux performances indiquées pour
le jeu de test :

  Modèle                               MAE (minutes)   RMSE (minutes)
  ---------------------------------- --------------- ----------------
  Régression linéaire                           6,76             8,83
  Arbre de décision (profondeur 9)              1,45             2,34

L'arbre de décision a été retenu, car ses erreurs MAE et RMSE sont
nettement plus faibles que celles de la régression linéaire sur le jeu
de test.

Autres résultats rapportés pour l'arbre de décision :

-   Erreur absolue maximale : 15,3 minutes.
-   Biais moyen : -0,09 minute.
-   Environ 53 % des prédictions ont une erreur inférieure ou égale à 1
    minute.
-   Environ 79 % ont une erreur inférieure ou égale à 2 minutes.
-   Environ 95 % ont une erreur inférieure ou égale à 5 minutes.
-   307 situations correspondaient à une alerte réelle ; 11 alertes
    réelles n'ont pas été détectées et 22 fausses alertes ont été
    produites.

### Temps d'inférence

Le temps d'inférence est le temps nécessaire au modèle pour produire une
prédiction. Il est mesuré dans `preparation.py` et dans l'interface de
prédiction.


-   Temps moyen : 1.58 ms.
-   Temps médian : 1.54 ms.
-   Temps maximal : 4.26 ms.

Ces mesures sont expérimentales et peuvent varier selon la machine et
les conditions d'exécution. Elles ne constituent pas une garantie de
délai d'exécution.

## Limites

-   **Données simulées :** les 5 000 observations sont générées
    artificiellement. Les résultats ne représentent donc pas encore des
    mesures réelles effectuées dans un aéroport.
-   **Plages d'entraînement :** les données couvrent des files de 0 à
    200 passagers, de 1 à 6 lignes ouvertes et un débit d'arrivée de 2 à
    15 passagers par minute. Les prédictions en dehors de ces plages ne
    sont pas garanties fiables.
-   **Erreur de prédiction :** le modèle fournit une estimation et non
    une valeur exacte. Une erreur maximale de 15,3 minutes a été
    observée sur le jeu de test.
-   **Alertes :** l'évaluation a relevé 11 alertes réelles manquées et
    22 fausses alertes sur les 1 000 observations de test.
-   **Ressources :** le module recommande l'ouverture d'une ligne
    supplémentaire uniquement si une capacité supplémentaire est
    disponible. Il ne réalise pas lui-même l'ouverture physique de la
    ligne.
-   **Temps réel :** le temps d'inférence mesuré ne garantit pas le
    respect des deadlines du système. La gestion de ces deadlines relève
    de l'ordonnanceur temps réel.

## Conclusion

Le module IA estime le temps d'attente aux contrôles de sécurité à
partir de trois paramètres : le nombre de passagers en attente, le
nombre de lignes ouvertes et le débit d'arrivée. L'arbre de décision a
été retenu après comparaison avec la régression linéaire, car il obtient
de meilleures performances sur les données de test.

Le module M6 exploite cette estimation pour déclencher une alerte et
recommander l'ouverture d'une ligne supplémentaire lorsque cela est
possible. Les résultats restent toutefois à interpréter en tenant compte
du caractère simulé des données et des limites de prédiction du modèle.


# AI Smart Airport Checkpoint — Contrôle Temps Réel & Ordonnancement (Nœud A)

Ce dépôt contient le module **Systèmes Temps Réel & Ordonnancement** (**Nœud A**) du projet **AI Smart Airport Checkpoint**. Développé en langage C à l'aide des threads POSIX (`pthreads`) et d'horloges monotones haute résolution, il implémente l'exécution concurrente des tâches temps réel et fournit un simulateur déterministe monocœur comparant les politiques **Rate Monotonic (RM)**, **Deadline Monotonic (DM)** et **Earliest Deadline First (EDF)**.

## 📁 Contenu du Dépôt

| Fichier | Jalon | Description |
| :--- | :--- | :--- |
| `threads_demo.c` | **Jalon 3** | Prototype temps réel multi-thread POSIX implémentant les tâches périodiques ($T_1, T_2, T_4$) et la tâche sporadique événementielle ($T_3$) avec temporisation sans dérive (`CLOCK_MONOTONIC`) et synchronisation par mutex. |
| `scheduler_sim.c` | **Jalon 5** | Simulateur d'ordonnancement préemptif monocœur à pas discret ($1\text{ ms}$) comparant **RM**, **DM** et **EDF** sur un hyperpériode de $2000\text{ ms}$ sous Charge Normale ($U = 9,25\%$) et en Test de Stress en Surcharge, incluant le départage par priorité IA. |

## ⚙️ Modélisation des Tâches Temps Réel

Le contrôleur du poste de sécurité gère quatre tâches concurrentes ($T_1$ à $T_4$), caractérisées par leur temps d'exécution pire cas ($C$), leur période ou temps minimal d'inter-arrivée ($T$), et leur échéance relative ($D$) :

| ID Tâche | Nom | Type | $C$ (ms) | $T$ (ms) | $D$ (ms) | Rôle & Criticité |
| :--- | :--- | :--- | :---: | :---: | :---: | :--- |
| $T_1$ | `queue_monitor` | Périodique | 20 | 1000 | 1000 | Surveille l'état de la file à $1\text{ Hz}$ et transmet les messages `QUEUE_UPDATE` au module IA (Nœud B). |
| $T_2$ | `arrival_updater` | Périodique | 15 | 500 | 300 | Actualise le flux d'arrivée des passagers (`pax/min`). Échéance contrainte ($D < T$). |
| $T_3$ | `decision_maker` | Sporadique | 30 | 1000 (min) | 200 | **Critique :** Déclenchée sur alerte ($\text{temps\_attente} > 15\text{ min}$) pour ouvrir une voie supplémentaire ($\text{max } 6$). |
| $T_4$ | `system_logger` | Périodique | 25 | 2000 | 2000 | Enregistre un instantané complet et cohérent de l'état du système toutes les 2 secondes. |

### Budget Temporel de Bout en Bout (Chaîne Critique de $200\text{ ms}$)

* **Inférence IA (Nœud B) :** $1,58\text{ ms}$ en moyenne, $4,26\text{ ms}$ au maximum observé (marge de sécurité de $10\text{ ms}$ allouée).
* **Décision Temps Réel ($T_3$) :** $30\text{ ms}$ de temps d'exécution.
* **Marge Réseau Restante :** $200 - (10 + 30) = \mathbf{160\text{ ms}}$ disponibles pour les communications TCP entre le Nœud A et le Nœud B.

## 🛠️ Compilation & Exécution

Les deux programmes sont écrits en C standard (C11) avec les API POSIX et se compilent sans modification sous **Linux** et **Windows (MinGW-w64 / MSYS2)**.

### 1. Compiler les exécutables

```bash
# Compiler le Jalon 3 (Prototype Multi-Thread POSIX)
gcc -Wall -Wextra -O2 -pthread threads_demo.c -o threads_demo

# Compiler le Jalon 5 (Simulateur d'Ordonnancement RM vs DM vs EDF)
gcc -Wall -Wextra -O2 scheduler_sim.c -o scheduler_sim
```

*(Sous Windows PowerShell/CMD avec MinGW, ajoutez l'extension `.exe` aux noms des fichiers de sortie.)*

### 2. Lancer les programmes

```bash
# Exécuter la démonstration multi-thread en direct (durée : 6 secondes)
./threads_demo

# Exécuter le simulateur comparatif RM vs DM vs EDF (et sauvegarder les traces)
./scheduler_sim > m5_results.txt
```

## 📊 Principaux Résultats Expérimentaux

### 1. Prototype Multi-Thread (`threads_demo.c`)

* **Périodicité sans dérive :** Utilisation de `clock_gettime(CLOCK_MONOTONIC, ...)` et de cibles de réveil absolues avec `nanosleep()` afin d'éviter toute accumulation d'erreurs temporelles.
* **Gestion événementielle sporadique :** $T_3$ reste bloquée sans consommation CPU sur `pthread_cond_wait()` jusqu'à ce que $T_1$ détecte un temps d'attente estimé $> 15,0\text{ min}$ et envoie un signal via `pthread_cond_signal()`.
* **Observation de la gigue système (OS Jitter) :** Sous Windows (OS généraliste), un décalage de réveil de $8\text{ à }13\text{ ms}$ est observé en raison de la granularité par défaut de l'horloge système ($15,6\text{ ms}$), illustrant la différence avec un RTOS dédié.

### 2. Étude Comparative des Politiques d'Ordonnancement (`scheduler_sim.c`)

* **Charge Normale ($U = 9,25\%$) :** Largement inférieure à la borne de Liu & Layland ($75,68\%$ pour $n = 4$). **RM, DM et EDF** respectent tous **9 / 9 échéances** (`0 échec`) avec des chronogrammes identiques.
* **Test de Stress en Surcharge ($U > 100\%$) :**
  * **Rate Monotonic (RM)** attribue les priorités selon la période $T$ ($T_2 [500\text{ ms}] > T_3 [1000\text{ ms}]$), ignorant l'échéance relative plus stricte de $T_3$ ($200\text{ ms}$) et bloquant l'ouverture d'urgence des voies lors des pics.
  * **Deadline Monotonic (DM)** attribue les priorités selon l'échéance relative $D$ ($T_3 [200\text{ ms}] > T_2 [300\text{ ms}] > T_1 [1000\text{ ms}] > T_4 [2000\text{ ms}]$), garantissant que $T_3$ préempte immédiatement les tâches moins urgentes lorsque $C_3 < D_3$ ($160\text{ ms} < 200\text{ ms}$).
  * **Earliest Deadline First (EDF)** ordonnance dynamiquement selon l'échéance absolue la plus proche ($t_{\text{arrivée}} + D$) et utilise la priorité indicative de l'IA (`CRITICAL > HIGH > NORMAL`) uniquement comme critère de départage (*tie-breaker*) en cas d'égalité stricte d'échéance.
  * **Remarque sur le dépassement lourd ($C_3 > D_3$ à $U = 121\%$) :** Avec la configuration par défaut de `scheduler_sim.c` ($C_3 = 250\text{ ms} > D_3 = 200\text{ ms}$), la préemption de $T_2$ par une tâche en dépassement déclenche l'**effet domino EDF/Priorité** (`2/9` jobs réussis contre `4/9` sous RM), démontrant l'importance d'un contrôle d'admission ou d'un temps d'exécution borné ($C_3 = 160\text{ ms}$, $U = 112\%$).