# Recommender Systems

A recommender system predicts what a user will like from what they (and people like them) have already done.
Netflix, YouTube, Spotify and Amazon all run on them. This folder collects recommender projects, from the
simplest correlation-based model up to more advanced ones.

## Projects

| Notebook | Technique | Dataset |
| :--- | :--- | :--- |
| [`Recommender_Netflix.ipynb`](Recommender_Netflix.ipynb) | Item-based collaborative filtering (Pearson correlation) | Netflix movie ratings (Kaggle) |

## 1. Netflix Movie Recommender

**Question it answers:** "People who rated *2 Fast 2 Furious* highly, what else did they rate highly?"

### Dataset
Netflix ratings dataset from [Kaggle](https://www.kaggle.com/search?q=Netflix_Dataset_Rating). Two CSV files:

| File | Columns |
| :--- | :--- |
| `Netflix_Dataset_Movie.csv` | `Movie_ID`, `Year`, `Name` |
| `Netflix_Dataset_Rating.csv` | `User_ID`, `Rating` (1 to 5), `Movie_ID` |

### How it works
1. **Load** both CSV files with pandas.
2. **Merge** them on `Movie_ID`, so every rating row also carries the movie name.
3. **Pivot** into a user by movie matrix: one row per user, one column per movie, each cell is that user's rating (empty if the user never rated it).
4. **Pick a movie** column (here `2 Fast 2 Furious`).
5. **Correlate** that column with every other column (`corrwith`). A high Pearson correlation means users rated both movies in a similar way.
6. **Sort** by correlation. The top results are the recommendations.

### Run it
- **Google Colab (as written):** upload both CSV files to `/content/`, then run all cells.
- **Locally:** `pip install pandas jupyter`, put the CSV files next to the notebook, and change the paths in the first cell from `/content/...` to `Netflix_Dataset_Movie.csv` and `Netflix_Dataset_Rating.csv`.

### Limitations (ideas for the next project)
- Movies with only a handful of shared raters can get a perfect correlation by chance. Filtering by a minimum number of ratings fixes this.
- The pivot table is huge and mostly empty. Sparse matrices (`scipy.sparse`) scale much better.
- Correlation ignores *what* a movie is. Content-based filtering (genres, cast) and matrix factorization (SVD) are the natural next steps.
