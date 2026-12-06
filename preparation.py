# Bibliothèque pandas utilisée pour charger les données et créer des tableaux de données.
import pandas as pd
# Fonction de scikit-learn qui partage les données entre les ensembles d'entraînement et de test.
from sklearn.model_selection import train_test_split

# Charge le fichier CSV contenant les données dans un tableau pandas nommé df.
df = pd.read_csv("queue_data.csv")
# Affiche le nombre total de valeurs manquantes et le nombre de lignes en double du tableau.
print("valeurs manquantes :", df.isna().sum().sum(), "| doublons :", df.duplicated().sum())

X = df[["queue_count", "open_lanes", "arrival_rate_per_min"]]   # entrées
y = df["wait_time_min"]                                          # sortie

# Garde 20 % des données pour le test et fixe le hasard pour obtenir toujours la même séparation.
X_train, X_test, y_train, y_test = train_test_split(
    X, y, test_size=0.2, random_state=42)
# Affiche les dimensions des ensembles d'entraînement et de test.
print("train :", X_train.shape, "| test :", X_test.shape)

# Section dédiée à l'entraînement des modèles.

import numpy as np, joblib
from sklearn.linear_model import LinearRegression
from sklearn.tree import DecisionTreeRegressor
from sklearn.model_selection import GridSearchCV
from sklearn.metrics import mean_absolute_error, mean_squared_error

# Modèle 1 : régression linéaire utilisée comme modèle de référence.
# Crée puis entraîne immédiatement le modèle linéaire sur les données d'entraînement.
lin = LinearRegression().fit(X_train, y_train)

# Modèle 2 : arbre de décision dont la profondeur est choisie par validation croisée sur les données d'entraînement.
# Configure la recherche de profondeur avec cinq découpages de validation croisée et une mesure basée sur l'erreur absolue.
grid = GridSearchCV(DecisionTreeRegressor(random_state=42),
                    {"max_depth": [3, 5, 7, 9, 12, None]},
                    cv=5, scoring="neg_mean_absolute_error").fit(X_train, y_train)
# Conserve le meilleur arbre trouvé pendant la recherche par validation croisée.
tree = grid.best_estimator_
# Affiche la profondeur maximale retenue comme meilleure configuration.
print("meilleure profondeur :", grid.best_params_)

for nom, m in [("Régression linéaire", lin), ("Arbre de décision", tree)]:
    # Parcourt séparément les ensembles d'entraînement et de test.
    for jeu, Xa, ya in [("train", X_train, y_train), ("test", X_test, y_test)]:
        # Produit les attentes prédites pour l'ensemble actuellement parcouru.
        p = m.predict(Xa)
        # Affiche le nom du modèle, le jeu concerné, la MAE arrondie et la RMSE arrondie.
        print(nom, jeu, "MAE =", round(mean_absolute_error(ya, p), 2),
              "| RMSE =", round(np.sqrt(mean_squared_error(ya, p)), 2))

joblib.dump(tree, "model_wait_time.joblib")   # sauvegarde du modèle retenu

# Section consacrée à l'évaluation du modèle retenu.

import matplotlib.pyplot as plt

# Calcule les prédictions de l'arbre pour toutes les situations de l'ensemble de test.
pred = tree.predict(X_test)
# Calcule pour chaque exemple l'écart entre la prédiction et la valeur réelle.
err = pred - y_test

# Affiche la moyenne des écarts absolus arrondie à deux décimales.
print("MAE  :", round(mean_absolute_error(y_test, pred), 2))
# Affiche la racine de l'erreur quadratique moyenne arrondie à deux décimales.
print("RMSE :", round(np.sqrt(mean_squared_error(y_test, pred)), 2))
# Affiche la plus grande erreur absolue et l'erreur moyenne, qui indique le biais.
print("erreur max :", round(err.abs().max(), 2), "| biais :", round(err.mean(), 2))
# Parcourt les seuils d'erreur de 1, 2 et 5 minutes.
for s in (1, 2, 5):
    # Affiche la proportion de prédictions dont l'erreur absolue ne dépasse pas le seuil.
    print(f"erreurs <= {s} min :", round((err.abs() <= s).mean(), 3))

# Tableau d'exemples permettant de comparer les résultats prédits aux attentes réelles.
# Copie les dix premières lignes des caractéristiques du jeu de test dans un nouveau tableau.
ex = X_test.head(10).copy()
# Ajoute une colonne contenant les dix valeurs réelles correspondantes.
ex["attente_reelle"] = y_test.head(10).values
# Ajoute une colonne contenant les dix prédictions arrondies à deux décimales.
ex["attente_predite"] = pred[:10].round(2)
# Ajoute une colonne contenant l'écart arrondi entre la prédiction et la valeur réelle.
ex["erreur"] = (ex["attente_predite"] - ex["attente_reelle"]).round(2)
# Affiche le tableau des caractéristiques et des résultats pour les dix exemples.
print(ex)

# Détection du dépassement du seuil d'attente de 15 minutes.
# Crée une série booléenne indiquant les alertes réellement présentes dans les données.
real_alert = y_test > 15
# Crée une série booléenne indiquant les alertes prédites par l'arbre.
pred_alert = pd.Series(pred, index=y_test.index) > 15
# Affiche les alertes réelles, les alertes réelles manquées et les fausses alertes.
print("alertes réelles :", int(real_alert.sum()),
      "| manquées :", int((real_alert & ~pred_alert).sum()),
      "| fausses alertes :", int((~real_alert & pred_alert).sum()))

# Graphique comparant les attentes prédites aux attentes réellement mesurées.
plt.figure(figsize=(5.5, 5))
plt.scatter(y_test, pred, s=8, alpha=0.5)
m = max(y_test.max(), pred.max())
plt.plot([0, m], [0, m], "r--", label="prédiction parfaite")
plt.xlabel("Attente réelle (min)"); plt.ylabel("Attente prédite (min)")
plt.title("Arbre de décision : prédit vs réel (jeu de test)")
plt.legend(); plt.tight_layout()
plt.savefig("pred_vs_reel.png", dpi=150)
plt.show()


# Section consacrée à la mesure du temps d'inférence du modèle.

import time

# Initialise une liste qui recevra les durées individuelles de prédiction.
times = []
# Répète la mesure pour 500 situations prises dans l'ensemble de test.
for i in range(500):
    # Extrait une seule situation sous forme de tableau de données contenant une ligne.
    ligne = X_test.iloc[[i]]                
    # Récupère l'instant précis juste avant l'appel de prédiction.
    t0 = time.perf_counter()
    # Demande à l'arbre de prédire l'attente pour cette seule situation.
    tree.predict(ligne)
    # Calcule la durée écoulée en millisecondes et ajoute cette durée à la liste.
    times.append((time.perf_counter() - t0) * 1000)   # conversion en ms

times = np.array(times)
print("moyenne :", round(times.mean(), 3), "ms")
print("médiane :", round(np.median(times), 3), "ms")
print("maximum :", round(times.max(), 3), "ms")